#pragma once

#include <rawrbox/render/materials/instanced.hpp>
#include <rawrbox/render/models/instance.hpp>
#include <rawrbox/render/models/model.hpp>
#include <rawrbox/render/render_config.hpp>
#include <rawrbox/utils/dirty_ranges.hpp>

#include <DynamicBuffer.hpp>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <numeric>
#include <optional>
#include <ranges>

namespace rawrbox {
	static constexpr uint64_t MAX_INSTANCES = RB_RENDER_MAX_INSTANCE_BUFFER_SIZE / sizeof(rawrbox::Instance);

	template <typename M = rawrbox::MaterialInstanced>
		requires(std::derived_from<M, rawrbox::MaterialBase>)
	class InstancedModel : public rawrbox::ModelBase<M> {
	protected:
		std::unique_ptr<Diligent::DynamicBuffer> _dataBuffer = nullptr;
		std::vector<rawrbox::Instance> _instances = {};

		Diligent::RefCntAutoPtr<Diligent::IBuffer> _directIndices;
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _shadowIndices;

		Diligent::RefCntAutoPtr<Diligent::IBuffer> _visibleBuffer;
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _visibility;
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _argsBuffer;

		Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> _instanceBind;
		uint32_t _instanceBindVersion = 0;

		rawrbox::BBOX _instanceBounds = {};
		bool _instanceBoundsDirty = true;
		rawrbox::DirtyRanges _dirtyInstances = {};

		uint32_t _capacity = 0;
		uint32_t _cullTotal = 0;
		uint32_t _gpuCullMin = RB_RENDER_GPU_CULL_MIN_INSTANCES;
		uint64_t _limit = MAX_INSTANCES;
		bool _resetVIS = true;
		uint64_t _maxInstances = MAX_INSTANCES;

		void updateBuffers() override {
			rawrbox::ModelBase<M>::updateBuffers();

			this->_resetVIS = true;
			this->_instanceBoundsDirty = true;
		}

		[[nodiscard]] uint32_t bufferCapacity(size_t requested) const {
			if (this->_instances.size() > this->_maxInstances) RAWRBOX_CRITICAL("Too many instances {}!. Max is {}! Increase max instances / RB_RENDER_MAX_INSTANCE_BUFFER_SIZE", this->_instances.size(), this->_maxInstances);
			return static_cast<uint32_t>(std::clamp<uint64_t>(requested, 1U, this->_maxInstances));
		}

		virtual void resizeBuffer(size_t count) {
			auto* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			const uint32_t capacity = this->bufferCapacity(count);
			this->_instances.reserve(capacity);

			Diligent::DynamicBuffer* data = &this->getDataBuffer();
			if (data == this->_dataBuffer.get()) {
				this->_dataBuffer->Resize(rawrbox::RENDERER->device(), context, sizeof(rawrbox::Instance) * static_cast<uint64_t>(capacity), true);
			}

			this->createCullBuffers(capacity);
		}

		[[nodiscard]] static bool isSame(const rawrbox::Instance& a, const rawrbox::Instance& b) {
			return std::memcmp(&a, &b, sizeof(rawrbox::Instance)) == 0;
		}

		[[nodiscard]] Diligent::DynamicBuffer& getDataBuffer() const {
			auto* source = this->_mesh->template getOwner<rawrbox::InstancedModel<M>>();
			return source != nullptr && source != this ? *source->_dataBuffer : *this->_dataBuffer;
		}

		virtual void createInstanceBind() {
			auto* buffer = this->getDataBuffer().GetBuffer();
			if (buffer == nullptr) RAWRBOX_CRITICAL("Instance buffer not initialized");

			RAWRBOX_DESTROY(this->_instanceBind);
			rawrbox::BindlessManager::instanceSignature->CreateShaderResourceBinding(&this->_instanceBind, true);
			if (this->_instanceBind == nullptr) RAWRBOX_CRITICAL("Failed to create instance binding");

			auto* variable = this->_instanceBind->GetVariableByName(Diligent::SHADER_TYPE_VERTEX, "Instances");
			if (variable == nullptr) RAWRBOX_CRITICAL("Failed to find instance variable");

			variable->Set(buffer->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
			this->_instanceBindVersion = this->getDataBuffer().GetVersion();
		}

		virtual void bindInstances() {
			if (this->_instanceBind == nullptr || this->_instanceBindVersion != this->getDataBuffer().GetVersion()) this->createInstanceBind();
			rawrbox::RENDERER->context()->CommitShaderResources(this->_instanceBind, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
		}

		[[nodiscard]] virtual bool useGPUCulling() const {
			return this->_instances.size() >= this->_gpuCullMin;
		}

		// CULLING ---
		virtual void createCullBuffers(const uint32_t items) {
			auto* device = rawrbox::RENDERER->device();
			if (device == nullptr) RAWRBOX_CRITICAL("Device is not set!");

			RAWRBOX_DESTROY(this->_visibleBuffer);
			RAWRBOX_DESTROY(this->_visibility);
			RAWRBOX_DESTROY(this->_argsBuffer);
			RAWRBOX_DESTROY(this->_directIndices);
			RAWRBOX_DESTROY(this->_shadowIndices);

			const uint32_t capacity = std::max(items, 1U);

			Diligent::BufferDesc visibleDesc;
			visibleDesc.Name = "RawrBox::Buffer::Cull::Visible";
			visibleDesc.Usage = Diligent::USAGE_DEFAULT;
			visibleDesc.Mode = Diligent::BUFFER_MODE_STRUCTURED;
			visibleDesc.BindFlags = Diligent::BIND_VERTEX_BUFFER | Diligent::BIND_UNORDERED_ACCESS;
			visibleDesc.ElementByteStride = sizeof(uint32_t);
			visibleDesc.Size = static_cast<uint64_t>(capacity) * rawrbox::Occlusion::RECORDS * sizeof(uint32_t);

			Diligent::BufferDesc visibilityDesc;
			visibilityDesc.Name = "RawrBox::Buffer::Cull::Visibility";
			visibilityDesc.Usage = Diligent::USAGE_DEFAULT;
			visibilityDesc.Mode = Diligent::BUFFER_MODE_STRUCTURED;
			visibilityDesc.BindFlags = Diligent::BIND_UNORDERED_ACCESS;
			visibilityDesc.ElementByteStride = sizeof(uint32_t);
			visibilityDesc.Size = static_cast<uint64_t>(capacity) * sizeof(uint32_t);

			Diligent::BufferDesc argsDesc;
			argsDesc.Name = "RawrBox::Buffer::Cull::Args";
			argsDesc.Usage = Diligent::USAGE_DEFAULT;
			argsDesc.Mode = Diligent::BUFFER_MODE_RAW;
			argsDesc.BindFlags = Diligent::BIND_UNORDERED_ACCESS | Diligent::BIND_INDIRECT_DRAW_ARGS;
			argsDesc.ElementByteStride = sizeof(uint32_t);
			argsDesc.Size = rawrbox::Occlusion::RECORDS * rawrbox::Occlusion::DRAW_ARGS * sizeof(uint32_t);

			device->CreateBuffer(visibleDesc, nullptr, &this->_visibleBuffer);
			device->CreateBuffer(visibilityDesc, nullptr, &this->_visibility);
			device->CreateBuffer(argsDesc, nullptr, &this->_argsBuffer);
			if (this->_visibleBuffer == nullptr || this->_visibility == nullptr || this->_argsBuffer == nullptr) RAWRBOX_CRITICAL("Failed to create culling buffers");

			// DIRECT INDICES ---
			std::vector<uint32_t> indices(capacity);
			std::iota(indices.begin(), indices.end(), 0U);

			Diligent::BufferDesc indicesDesc;
			indicesDesc.Name = "RawrBox::Buffer::Instance::Direct";
			indicesDesc.Usage = Diligent::USAGE_IMMUTABLE;
			indicesDesc.BindFlags = Diligent::BIND_VERTEX_BUFFER;
			indicesDesc.Size = indices.size() * sizeof(uint32_t);

			const Diligent::BufferData indicesData(indices.data(), indicesDesc.Size);
			device->CreateBuffer(indicesDesc, &indicesData, &this->_directIndices);
			if (this->_directIndices == nullptr) RAWRBOX_CRITICAL("Failed to create direct instance indices");
			// -----------

			// SHADOW INDICES ---
			Diligent::BufferDesc shadowDesc;
			shadowDesc.Name = "RawrBox::Buffer::Instance::Shadow";
			shadowDesc.Usage = Diligent::USAGE_DEFAULT;
			shadowDesc.Mode = Diligent::BUFFER_MODE_STRUCTURED;
			shadowDesc.BindFlags = Diligent::BIND_VERTEX_BUFFER | Diligent::BIND_UNORDERED_ACCESS;
			shadowDesc.ElementByteStride = sizeof(uint32_t);
			shadowDesc.Size = indices.size() * 2U * sizeof(uint32_t);

			device->CreateBuffer(shadowDesc, nullptr, &this->_shadowIndices);
			if (this->_shadowIndices == nullptr) RAWRBOX_CRITICAL("Failed to create shadow instance indices");
			// -----------

			this->_capacity = items;
			this->_cullTotal = 0;
			this->_resetVIS = true;
		}

		[[nodiscard]] virtual rawrbox::OcclusionInstances getCullBatch() {
			const uint32_t total = static_cast<uint32_t>(this->_instances.size());
			const bool reset = this->_resetVIS || total < this->_cullTotal;

			return {
			    .instances = this->getDataBuffer().GetBuffer(),
			    .visibility = this->_visibility,
			    .visible = this->_visibleBuffer,
			    .args = this->_argsBuffer,

			    .matrix = this->getMatrix(),
			    .bounds = this->getCachedVertexBounds(),
			    .draw = this->getCullDraw(*this->_mesh),

			    .total = total,
			    .capacity = this->_capacity,
			    .previous = reset ? 0U : this->_cullTotal};
		}

		virtual void drawInstances(bool indirect, uint32_t record) {
			auto* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			this->bindBuffers();

			if (indirect) { // For billboards / transparents
				const uint64_t offset = static_cast<uint64_t>(record) * this->_capacity * sizeof(uint32_t);
				Diligent::IBuffer* visible = this->_visibleBuffer;

				context->SetVertexBuffers(1, 1, &visible, &offset, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_NONE);
			}

			// BIND MATERIALS + TEXTURES ----
			this->_material->bindPipeline(*this->_mesh);

			this->bindInstances();
			this->_material->resetUniformBinds();

			bool updated = this->_material->bindVertexUniforms(*this->_mesh, this->getMatrix());
			updated |= this->_material->bindVertexSkinnedUniforms(*this->_mesh);
			updated |= this->_material->bindPixelUniforms(*this->_mesh);
			// -----------

			auto flags = Diligent::DRAW_FLAG_VERIFY_ALL; // Instanced buffers are only updated once
			if (!updated) flags |= Diligent::DRAW_FLAG_DYNAMIC_RESOURCE_BUFFERS_INTACT;

			if (indirect) {
				Diligent::DrawIndexedIndirectAttribs attribs;

				attribs.pAttribsBuffer = this->_argsBuffer;
				attribs.DrawArgsOffset = static_cast<uint64_t>(record) * rawrbox::Occlusion::DRAW_ARGS * sizeof(uint32_t);
				attribs.IndexType = Diligent::VT_UINT32;
				attribs.Flags = flags;
				attribs.AttribsBufferStateTransitionMode = Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION;

				context->DrawIndexedIndirect(attribs);
				return;
			}

			Diligent::DrawIndexedAttribs DrawAttrs;
			DrawAttrs.IndexType = Diligent::VT_UINT32;
			DrawAttrs.FirstIndexLocation = this->_mesh->baseIndex;
			DrawAttrs.BaseVertex = this->_mesh->baseVertex;
			DrawAttrs.NumIndices = this->_mesh->totalIndex;
			DrawAttrs.NumInstances = static_cast<uint32_t>(std::min<uint64_t>(this->_instances.size(), this->_limit));
			DrawAttrs.Flags = flags;

			context->DrawIndexed(DrawAttrs);
		}
		// -----------

	public:
		explicit InstancedModel(size_t instanceSize = 0, uint64_t maxInstances = MAX_INSTANCES) : _maxInstances(std::clamp<uint64_t>(maxInstances, 1U, MAX_INSTANCES)) {
			if (instanceSize != 0) this->_instances.reserve(std::min<uint64_t>(instanceSize, this->_maxInstances));
		}

		InstancedModel(const InstancedModel&) = delete;
		InstancedModel(InstancedModel&&) = delete;
		InstancedModel& operator=(const InstancedModel&) = delete;
		InstancedModel& operator=(InstancedModel&&) = delete;
		~InstancedModel() override {
			RAWRBOX_DESTROY(this->_visibleBuffer);
			RAWRBOX_DESTROY(this->_visibility);
			RAWRBOX_DESTROY(this->_argsBuffer);
			RAWRBOX_DESTROY(this->_directIndices);
			RAWRBOX_DESTROY(this->_shadowIndices);
			RAWRBOX_DESTROY(this->_instanceBind);

			this->_dataBuffer.reset();
			this->_instances.clear();
		}

		virtual void setTemplate(rawrbox::Mesh<typename M::vertexBufferType> mesh) {
			if (mesh.empty() && this->isUploaded() && !this->isDynamic()) RAWRBOX_CRITICAL("Invalid mesh! Missing vertices / indices!");
			*this->_mesh = std::move(mesh);
			this->_mesh->owner = this;

			if (this->isUploaded() && this->isDynamic()) {
				this->updateBuffers();
			} else {
				this->_vertexBoundsDirty = true;
				this->_instanceBoundsDirty = true;
			}
		}

		[[nodiscard]] virtual rawrbox::Mesh<typename M::vertexBufferType>& getTemplate() const {
			if (this->_mesh == nullptr) RAWRBOX_CRITICAL("Invalid mesh! Missing vertices / indices!");
			return *this->_mesh;
		}

		virtual void addInstance(const rawrbox::Instance& instance) {
			this->_instances.push_back(instance);
		}

		virtual void removeInstance(size_t i = 0) {
			if (i >= this->_instances.size()) RAWRBOX_CRITICAL("Failed to find instance");
			this->_instances.erase(this->_instances.begin() + i);
		}

		virtual void updateRange(size_t first, size_t count = 1) {
			if (first + count > this->_instances.size()) RAWRBOX_CRITICAL("Instance range out of bounds");
			this->_dirtyInstances.push(first * sizeof(rawrbox::Instance), count * sizeof(rawrbox::Instance));
		}

		[[nodiscard]] rawrbox::Instance& getInstance(size_t i = 0) {
			if (i >= this->_instances.size()) RAWRBOX_CRITICAL("Failed to find instance");
			return this->_instances[i];
		}

		virtual std::vector<rawrbox::Instance>& instances() { return this->_instances; }
		[[nodiscard]] virtual size_t count() const { return this->_instances.size(); }

		virtual void shareInstances(rawrbox::InstancedModel<M>* source) {
			if (source == this) RAWRBOX_CRITICAL("Cannot share own instance");

			this->_mesh->owner = source == nullptr ? this : source;

			if (source == nullptr && this->_dataBuffer != nullptr) {
				this->resizeBuffer(std::max<size_t>(this->_instances.size(), this->_capacity));
				this->updateInstances();
			}

			this->_instanceBindVersion = 0;
			RAWRBOX_DESTROY(this->_instanceBind);
		}

		virtual void setLimit(uint64_t limit) { this->_limit = limit; }
		[[nodiscard]] virtual uint64_t getLimit() const { return this->_limit; }

		virtual bool setInstances(std::vector<rawrbox::Instance>&& instances) {
			const bool sameSize = instances.size() == this->_instances.size();

			size_t first = 0;
			size_t last = instances.size();

			if (sameSize) {
				const auto front = std::ranges::mismatch(instances, this->_instances, isSame);
				if (front.in1 == instances.end()) return false;

				const auto back = std::ranges::mismatch(instances | std::views::reverse, this->_instances | std::views::reverse, isSame);

				first = static_cast<size_t>(std::distance(instances.begin(), front.in1));
				last = instances.size() - 1 - static_cast<size_t>(std::distance(instances.rbegin(), back.in1));
			}

			this->_instances.swap(instances);
			if (this->_dataBuffer == nullptr) {
				this->_instanceBoundsDirty = true;
			} else if (sameSize) {
				this->updateInstances(first, last - first + 1);
			} else {
				this->updateInstances();
			}

			return true;
		}

		virtual void reserve(size_t instances) {
			if (instances > this->_maxInstances) RAWRBOX_CRITICAL("Cannot reserve {} instances! Max is {}! Increase max instances / RB_RENDER_MAX_INSTANCE_BUFFER_SIZE", instances, this->_maxInstances);
			this->_instances.reserve(instances);
			if (this->_dataBuffer == nullptr || instances <= this->_capacity) return;

			this->resizeBuffer(instances);
			if (!this->_instances.empty()) this->updateInstances();
		}

		void setCullBounds(std::optional<rawrbox::BBOX> bounds) override {
			if (this->_cullBounds == bounds) return;

			rawrbox::ModelBase<M>::setCullBounds(bounds);
			this->_instanceBoundsDirty = true;
		}

		[[nodiscard]] const rawrbox::BBOX& getInstanceBounds() {
			if (!this->_instanceBoundsDirty) return this->_instanceBounds;

			this->_instanceBoundsDirty = false;
			this->_instanceBounds = {};

			const auto& local = this->getCachedVertexBounds();
			if (local.isInfinite()) return this->_instanceBounds;

			for (size_t i = 0; i < this->_instances.size(); i++) {
				const auto bounds = local.transform(this->_instances[i].getMatrix());

				if (i == 0) {
					this->_instanceBounds = bounds;
				} else {
					this->_instanceBounds.combine(bounds);
				}
			}

			return this->_instanceBounds;
		}

		virtual void setGPUCullThreshold(uint32_t instances) { this->_gpuCullMin = instances; }
		[[nodiscard]] virtual uint32_t getGPUCullThreshold() const { return this->_gpuCullMin; }

		void upload(rawrbox::UploadType type = rawrbox::UploadType::STATIC) override {
			rawrbox::ModelBase<M>::upload(type);

			auto* device = rawrbox::RENDERER->device();
			auto size = this->_instances.size();

			// INSTANCE BUFFER ----
			Diligent::BufferDesc InstBuffDesc;
			InstBuffDesc.ElementByteStride = sizeof(rawrbox::Instance);
			InstBuffDesc.Name = "RawrBox::Buffer::Instance";
			InstBuffDesc.Usage = Diligent::USAGE_SPARSE;
			InstBuffDesc.Mode = Diligent::BUFFER_MODE_STRUCTURED;
			InstBuffDesc.BindFlags = Diligent::BIND_SHADER_RESOURCE;

			Diligent::DynamicBufferCreateInfo dynamicBuff;
			dynamicBuff.Desc = InstBuffDesc;
			dynamicBuff.VirtualSize = sizeof(rawrbox::Instance) * this->_maxInstances;

			const uint32_t capacity = this->bufferCapacity(this->_instances.capacity());

			this->_dataBuffer = std::make_unique<Diligent::DynamicBuffer>(device, dynamicBuff);
			this->_dataBuffer->Resize(device, rawrbox::RENDERER->context(), sizeof(rawrbox::Instance) * static_cast<uint64_t>(capacity), true);
			//  ---------------------

			// Barrier ----
			rawrbox::BarrierUtils::barrier({{this->_dataBuffer->GetBuffer(), Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});
			// ------------

			this->createCullBuffers(capacity);
			this->createInstanceBind();
			if (size != 0) this->updateInstances(); // Data was already added, then update the buffer
		}

		virtual void updateInstances(std::optional<size_t> first = std::nullopt, std::optional<size_t> count = std::nullopt) {
			if (this->_dataBuffer == nullptr) RAWRBOX_CRITICAL("Data buffer not valid! Did you call upload()?");

			auto* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			size_t start = first.value_or(0);
			if (start > this->_instances.size()) RAWRBOX_CRITICAL("Instance range out of bounds");

			size_t total = count.value_or(this->_instances.size() - start);
			if (start + total > this->_instances.size()) RAWRBOX_CRITICAL("Instance range out of bounds");

			// RESIZE ----
			if (this->_instances.size() > this->_capacity) {
				this->resizeBuffer(std::max<size_t>(this->_instances.size() + 16, static_cast<size_t>(this->_capacity) + this->_capacity / 2));

				start = 0;
				total = this->_instances.size();
			}
			//  ---------

			const bool full = total == this->_instances.size();
			if (full) {
				this->_resetVIS = true;
				this->_dirtyInstances.clear();
			}

			this->_instanceBoundsDirty = true;

			if (total == 0 || &this->getDataBuffer() != this->_dataBuffer.get()) return;
			context->UpdateBuffer(this->_dataBuffer->GetBuffer(), sizeof(rawrbox::Instance) * start, sizeof(rawrbox::Instance) * total, &this->_instances[start], Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
		}

		void bindBuffers() override {
			auto* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			this->internalUpdate();
			// --------------------------

			// Bind vertex and index buffers
			constexpr std::array<uint64_t, 2> offset = {0, 0};
			const std::array<Diligent::IBuffer*, 2> pBuffs = {this->_vbh, this->_directIndices};

			context->SetVertexBuffers(0, 2, pBuffs.data(), offset.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
			context->SetIndexBuffer(this->_ibh, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
			// ----
		}

		// SHADOWS ---
		[[nodiscard]] rawrbox::BBOX getShadowBounds() override {
			if (this->_instances.empty() || this->getCachedVertexBounds().isInfinite()) return rawrbox::BBOX::infinite();
			return this->getInstanceBounds().transform(this->getMatrix());
		}

		[[nodiscard]] bool getShadowInstances(rawrbox::ShadowInstances& instances) override {
			if (this->_instances.empty() || this->_mesh->empty() || !this->canCastShadows(*this->_mesh) || this->getCachedVertexBounds().isInfinite()) return false;

			instances = {
			    .instances = this->getDataBuffer().GetBuffer(),
			    .indices = this->_shadowIndices,
			    .matrix = this->getMatrix(),
			    .bounds = this->getCachedVertexBounds(),
			    .total = static_cast<uint32_t>(this->_instances.size()),
			    .capacity = static_cast<uint32_t>(this->_shadowIndices->GetDesc().Size / sizeof(uint32_t))};

			return true;
		}

		void drawShadow(const rawrbox::ShadowDraw& draw) override {
			if (this->_instances.empty() || this->_mesh->empty() || !this->canCastShadows(*this->_mesh)) return;

			if (draw.bind) {
				this->bindBuffers();

				if (draw.culled) {
					constexpr uint64_t offset = 0;
					Diligent::IBuffer* indices = this->_shadowIndices;

					rawrbox::RENDERER->context()->SetVertexBuffers(1, 1, &indices, &offset, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_NONE);
				}
				this->_material->resetUniformBinds();
				this->bindShadowMesh(*this->_mesh, this->getMatrix());
				this->bindInstances();
			}

			const auto bounds = this->getShadowBounds();
			for (uint32_t view = 0; view < draw.views; view++) {
				draw.setView(view);
				draw.submit({bounds, this->_mesh->totalIndex, this->_mesh->baseIndex, this->_mesh->baseVertex, static_cast<uint32_t>(this->_instances.size()), view});
			}
		}
		// -----------

		void draw() override {
			if (!this->isUploaded()) RAWRBOX_CRITICAL("Failed to render model, vertex / index buffer is not uploaded");

			// PENDING INSTANCES ---
			if (!this->_dirtyInstances.empty()) {
				const auto ranges = this->_dirtyInstances.merge(this->_instances.size() * sizeof(rawrbox::Instance));

				if (this->_dirtyInstances.full()) {
					this->updateInstances();
				} else {
					for (const auto& range : ranges) {
						this->updateInstances(range.offset / sizeof(rawrbox::Instance), range.size / sizeof(rawrbox::Instance));
					}
				}

				this->_dirtyInstances.clear();
			}
			// -----------

			if (this->_instances.empty() || this->_mesh->empty() || this->_limit == 0U) return;

			// OCCLUSION ---
			auto* occlusion = rawrbox::RENDERER->occlusion();
			if (occlusion == nullptr) RAWRBOX_CRITICAL("Invalid occlusion pass");

			const bool recording = occlusion->isRecording();

			if (!this->_mesh->isCullable() || this->_mesh->isTransparent() || this->getCachedVertexBounds().isInfinite()) {
				if (recording && this->_mesh->isTransparent()) {
					occlusion->queue(*this);
				} else {
					this->drawInstances(false, 0);
				}

				return;
			}

			if (!this->useGPUCulling()) {
				if (this->getInstanceBounds().inFrustum(rawrbox::RENDERER->getPassCamera()->getViewProjMtx() * this->getMatrix())) this->drawInstances(false, 0);
				return;
			}

			const rawrbox::OcclusionInstances batch = this->getCullBatch();
			if (!recording) {
				occlusion->cull(batch);
				this->drawInstances(true, rawrbox::Occlusion::FRAME_RECORD);
				return;
			}

			if (batch.previous != 0U) this->drawInstances(true, rawrbox::Occlusion::EARLY_RECORD);

			occlusion->queue(batch);
			occlusion->queue(*this);

			this->_cullTotal = batch.total;
			this->_resetVIS = false;
			// -----------
		}

		void drawLate() override {
			if (this->_instances.empty() || this->_mesh->empty()) return;
			if (!this->_mesh->isCullable() || this->_mesh->isTransparent() || this->getCachedVertexBounds().isInfinite()) {
				this->drawInstances(false, 0);
				return;
			}

			this->drawInstances(true, rawrbox::Occlusion::FRAME_RECORD);
		}
	};
} // namespace rawrbox