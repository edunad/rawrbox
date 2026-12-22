#pragma once

#include <rawrbox/render/bindless.hpp>
#include <rawrbox/render/models/instanced.hpp>
#include <rawrbox/render/occlusion.hpp>
#include <rawrbox/render/utils/instance.hpp>
#include <rawrbox/render/utils/uniform_cache.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstring>
#include <memory>
#include <span>
#include <tuple>
#include <unordered_set>
#include <vector>

namespace rawrbox {
	template <typename M>
	concept supportsBatching = std::derived_from<M, rawrbox::MaterialBase> && requires(rawrbox::Instance& instance, rawrbox::BindlessVertexBuffer& vertex, rawrbox::BindlessPixelBuffer& pixel) {
		{ M::batchInstance(instance, vertex, pixel) } -> std::same_as<void>;
		{ M::batchUniforms(vertex, pixel) } -> std::same_as<void>;
	};

	struct BatchPart {
		uint32_t baseVertex = 0U;
		uint32_t firstIndex = 0U;
		uint32_t indexCount = 0U;
		uint32_t dirty = 0U;
	};

	struct BatchUniforms {
		rawrbox::BindlessVertexBuffer vertex = {};
		rawrbox::BindlessPixelBuffer pixel = {};

		bool operator==(const BatchUniforms& other) const { return this->vertex == other.vertex && this->pixel == other.pixel; }
		bool operator!=(const BatchUniforms& other) const { return !this->operator==(other); }
	};

	struct BatchEntry {
		size_t part = 0;

		rawrbox::BatchUniforms mesh = {};
		rawrbox::BatchUniforms shared = {};
	};

	struct BatchDraw {
		rawrbox::BBOX bounds = {};
		bool infinite = false;
	};

	struct BatchGroup {
		size_t part = 0;
		rawrbox::BatchUniforms uniforms = {};

		uint32_t first = 0U;
		uint32_t count = 0U;
	};

	template <rawrbox::supportsBatching M, typename S = M>
		requires(std::derived_from<S, rawrbox::MaterialBase> && std::same_as<typename M::vertexBufferType, typename S::vertexBufferType>)
	class InstancedBatch {
	protected:
		std::unique_ptr<M> _material = nullptr;

		// PARTS ---
		std::vector<rawrbox::InstancedModel<S>*> _models = {};
		std::vector<rawrbox::BatchPart> _parts = {};
		std::unordered_set<const rawrbox::InstancedModel<S>*> _batched = {};
		// -----------

		// DRAWS ---
		std::vector<rawrbox::BatchGroup> _groups = {};
		std::vector<rawrbox::BatchDraw> _draws = {};
		// -----------

		// BUFFERS ---
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _vbh;
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _ibh;

		Diligent::RefCntAutoPtr<Diligent::IBuffer> _dataBuffer;
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _argsBuffer;

		Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> _instanceBind;

		uint32_t _capacity = 0U;
		uint32_t _argsCapacity = 0U;
		// -----------

		[[nodiscard]] static std::tuple<bool, bool, uint32_t> getPipelineKey(const rawrbox::Mesh<typename M::vertexBufferType>& mesh) {
			return {mesh.getWireframe(), mesh.getLineMode(), static_cast<uint32_t>(mesh.culling)};
		}

		[[nodiscard]] virtual bool isSameGroup(const rawrbox::BatchEntry& a, const rawrbox::BatchEntry& b) const {
			return this->getPipelineKey(this->_models[a.part]->getTemplate()) == this->getPipelineKey(this->_models[b.part]->getTemplate()) && a.shared == b.shared;
		}

		[[nodiscard]] virtual bool isBefore(const rawrbox::BatchEntry& a, const rawrbox::BatchEntry& b) const {
			const std::tuple<bool, bool, uint32_t> keyA = this->getPipelineKey(this->_models[a.part]->getTemplate());
			const std::tuple<bool, bool, uint32_t> keyB = this->getPipelineKey(this->_models[b.part]->getTemplate());
			if (keyA != keyB) return keyA < keyB;

			const int vertex = std::memcmp(&a.shared.vertex, &b.shared.vertex, sizeof(rawrbox::BindlessVertexBuffer));
			if (vertex != 0) return vertex < 0;

			return std::memcmp(&a.shared.pixel, &b.shared.pixel, sizeof(rawrbox::BindlessPixelBuffer)) < 0;
		}

		[[nodiscard]] virtual bool canBatch(rawrbox::InstancedModel<S>& model) const {
			const uint32_t count = model.getDrawCount();
			if (count == 0U || count >= model.getGPUCullThreshold()) return false;

			const auto& mesh = model.getTemplate();
			return !mesh.empty() && !mesh.isTransparent();
		}

		[[nodiscard]] virtual bool isVisible(const rawrbox::BatchDraw& draw, const rawrbox::Matrix4x4& viewProj) const {
			return draw.infinite || draw.bounds.inFrustum(viewProj);
		}

		// BUFFERS ---
		[[nodiscard]] virtual bool isDirty() const {
			for (size_t i = 0; i < this->_models.size(); i++) {
				if (this->_parts[i].dirty != this->_models[i]->getDirty()) return true;
			}

			return false;
		}

		virtual void createMeshBuffers() {
			Diligent::IRenderDevice* device = rawrbox::RENDERER->device();
			if (device == nullptr) RAWRBOX_CRITICAL("Device is not set!");

			std::vector<typename M::vertexBufferType> vertices = {};
			std::vector<uint32_t> indices = {};

			this->_parts.clear();
			this->_parts.reserve(this->_models.size());

			for (auto* model : this->_models) {
				const auto& mesh = model->getTemplate();
				this->_parts.push_back({.baseVertex = static_cast<uint32_t>(vertices.size()),
				    .firstIndex = static_cast<uint32_t>(indices.size()),
				    .indexCount = static_cast<uint32_t>(mesh.indices.size()),
				    .dirty = model->getDirty()});

				vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
				indices.insert(indices.end(), mesh.indices.begin(), mesh.indices.end());
			}

			if (vertices.empty() || indices.empty()) {
				if (this->isUploaded()) return;
				RAWRBOX_CRITICAL("Invalid mesh! Missing vertices / indices!");
			}

			RAWRBOX_DESTROY(this->_vbh);
			RAWRBOX_DESTROY(this->_ibh);

			Diligent::BufferDesc VertBuffDesc;
			VertBuffDesc.Name = "RawrBox::Buffer::Batch::Vertex";
			VertBuffDesc.Usage = Diligent::USAGE_IMMUTABLE;
			VertBuffDesc.BindFlags = Diligent::BIND_VERTEX_BUFFER;
			VertBuffDesc.Size = vertices.size() * sizeof(typename M::vertexBufferType);

			Diligent::BufferDesc IndcBuffDesc;
			IndcBuffDesc.Name = "RawrBox::Buffer::Batch::Indices";
			IndcBuffDesc.Usage = Diligent::USAGE_IMMUTABLE;
			IndcBuffDesc.BindFlags = Diligent::BIND_INDEX_BUFFER;
			IndcBuffDesc.Size = indices.size() * sizeof(uint32_t);
			IndcBuffDesc.ElementByteStride = sizeof(uint32_t);

			const Diligent::BufferData VBData(vertices.data(), VertBuffDesc.Size);
			const Diligent::BufferData IBData(indices.data(), IndcBuffDesc.Size);

			device->CreateBuffer(VertBuffDesc, &VBData, &this->_vbh);
			device->CreateBuffer(IndcBuffDesc, &IBData, &this->_ibh);
			if (this->_vbh == nullptr || this->_ibh == nullptr) RAWRBOX_CRITICAL("Failed to create batch mesh buffers");

			// Barrier ----
			rawrbox::BarrierUtils::barrier({{this->_vbh.RawPtr(), Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_VERTEX_BUFFER, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE},
			    {this->_ibh.RawPtr(), Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_INDEX_BUFFER, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});
			// ------------
		}

		virtual void createDataBuffer(uint32_t capacity) {
			Diligent::IRenderDevice* device = rawrbox::RENDERER->device();
			if (device == nullptr) RAWRBOX_CRITICAL("Device is not set!");

			RAWRBOX_DESTROY(this->_dataBuffer);

			Diligent::BufferDesc desc;
			desc.Name = "RawrBox::Buffer::Batch::Instance";
			desc.Usage = Diligent::USAGE_DEFAULT;
			desc.Mode = Diligent::BUFFER_MODE_STRUCTURED;
			desc.BindFlags = Diligent::BIND_SHADER_RESOURCE;
			desc.ElementByteStride = sizeof(rawrbox::Instance);
			desc.Size = sizeof(rawrbox::Instance) * static_cast<uint64_t>(capacity);

			device->CreateBuffer(desc, nullptr, &this->_dataBuffer);
			if (this->_dataBuffer == nullptr) RAWRBOX_CRITICAL("Failed to create batch instance buffer");

			this->_capacity = capacity;
			this->createInstanceBind();
		}

		virtual void createArgsBuffer(uint32_t capacity) {
			Diligent::IRenderDevice* device = rawrbox::RENDERER->device();
			if (device == nullptr) RAWRBOX_CRITICAL("Device is not set!");

			RAWRBOX_DESTROY(this->_argsBuffer);

			Diligent::BufferDesc argsDesc;
			argsDesc.Name = "RawrBox::Buffer::Batch::Args";
			argsDesc.Usage = Diligent::USAGE_DEFAULT;
			argsDesc.BindFlags = Diligent::BIND_INDIRECT_DRAW_ARGS;
			argsDesc.Size = static_cast<uint64_t>(capacity) * rawrbox::Occlusion::DRAW_ARGS * sizeof(uint32_t);

			device->CreateBuffer(argsDesc, nullptr, &this->_argsBuffer);
			if (this->_argsBuffer == nullptr) RAWRBOX_CRITICAL("Failed to create batch draw args");

			this->_argsCapacity = capacity;
		}

		virtual void createInstanceBind() {
			if (this->_dataBuffer == nullptr) RAWRBOX_CRITICAL("Instance buffer not initialized");

			RAWRBOX_DESTROY(this->_instanceBind);
			rawrbox::BindlessManager::instanceSignature->CreateShaderResourceBinding(&this->_instanceBind, true);
			if (this->_instanceBind == nullptr) RAWRBOX_CRITICAL("Failed to create instance binding");

			Diligent::IShaderResourceVariable* variable = this->_instanceBind->GetVariableByName(Diligent::SHADER_TYPE_VERTEX, "Instances");
			if (variable == nullptr) RAWRBOX_CRITICAL("Failed to find instance variable");

			variable->Set(this->_dataBuffer->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
		}
		// -----------

		virtual void bindGroup(const rawrbox::BatchGroup& group) {
			Diligent::IDeviceContext* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			this->_material->bindPipeline(this->_models[group.part]->getTemplate());
			context->CommitShaderResources(this->_instanceBind, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);

			this->_material->resetUniformBinds();
			rawrbox::UniformCache::map(rawrbox::BindlessManager::signatureBufferVertex, group.uniforms.vertex);
			rawrbox::UniformCache::map(rawrbox::BindlessManager::signatureBufferPixel, group.uniforms.pixel);
		}

	public:
		InstancedBatch() : _material(std::make_unique<M>()) {}
		InstancedBatch(const InstancedBatch&) = delete;
		InstancedBatch(InstancedBatch&&) = delete;
		InstancedBatch& operator=(const InstancedBatch&) = delete;
		InstancedBatch& operator=(InstancedBatch&&) = delete;

		virtual ~InstancedBatch() {
			RAWRBOX_DESTROY(this->_vbh);
			RAWRBOX_DESTROY(this->_ibh);
			RAWRBOX_DESTROY(this->_dataBuffer);
			RAWRBOX_DESTROY(this->_argsBuffer);
			RAWRBOX_DESTROY(this->_instanceBind);

			this->_models.clear();
		}

		virtual void addModel(rawrbox::InstancedModel<S>& model) {
			if (this->isUploaded()) RAWRBOX_CRITICAL("Already uploaded!");
			model.setBatched(true);

			this->_models.push_back(&model);
		}

		[[nodiscard]] virtual bool isUploaded() const {
			return this->_vbh != nullptr && this->_ibh != nullptr;
		}

		[[nodiscard]] virtual bool isSupported() const {
			const Diligent::IRenderDevice* device = rawrbox::RENDERER->device();
			if (device == nullptr) RAWRBOX_CRITICAL("Device is not set!");

			const Diligent::DrawCommandProperties& draw = device->GetAdapterInfo().DrawCommand;

			constexpr const Diligent::DRAW_COMMAND_CAP_FLAGS flags = Diligent::DRAW_COMMAND_CAP_FLAG_DRAW_INDIRECT | Diligent::DRAW_COMMAND_CAP_FLAG_DRAW_INDIRECT_FIRST_INSTANCE | Diligent::DRAW_COMMAND_CAP_FLAG_NATIVE_MULTI_DRAW_INDIRECT;
			return (draw.CapFlags & flags) == flags && this->_models.size() <= draw.MaxDrawIndirectCount;
		}

		[[nodiscard]] virtual bool isBatched(const rawrbox::InstancedModel<S>& model) const {
			return this->_batched.contains(&model);
		}

		[[nodiscard]] virtual size_t count() const {
			return this->_draws.size();
		}

		virtual void upload() {
			if (!this->isSupported()) RAWRBOX_CRITICAL("Not supported by GPU!");
			if (this->isUploaded()) RAWRBOX_CRITICAL("Already uploaded!");

			if (this->_models.empty()) return;

			this->createMeshBuffers();
			this->_material->init();
		}

		virtual void update() {
			if (!this->isUploaded()) RAWRBOX_CRITICAL("Not uploaded!");

			const rawrbox::Occlusion* occlusion = rawrbox::RENDERER->occlusion();
			if (occlusion != nullptr && occlusion->isRecording()) RAWRBOX_CRITICAL("'InstancedBatch::update' cannot be called while occlusion is recording");

			this->_groups.clear();
			this->_draws.clear();
			this->_batched.clear();

			if (!this->isDirty()) this->createMeshBuffers();

			Diligent::IDeviceContext* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			// ENTRIES ---
			std::vector<rawrbox::BatchEntry> entries = {};
			for (size_t i = 0; i < this->_models.size(); i++) {
				auto& model = *this->_models[i];
				if (!this->canBatch(model)) continue;

				const auto& mesh = model.getTemplate();

				rawrbox::BatchEntry entry = {};
				entry.part = i;
				entry.mesh = {this->_material->template bindBaseUniforms<typename M::vertexBufferType>(mesh, model.getMatrix()), M::template bindBasePixelUniforms<typename M::vertexBufferType>(mesh)};
				entry.shared = entry.mesh;

				M::batchUniforms(entry.shared.vertex, entry.shared.pixel);
				entries.push_back(entry);
				this->_batched.insert(&model);
			}

			// MODELS ---
			for (auto* model : this->_models) {
				model->setBatched(this->_batched.contains(model) || model->count() == 0U); // Empty models
			}
			// -----------

			if (entries.empty()) return;
			std::ranges::stable_sort(entries, [this](const rawrbox::BatchEntry& a, const rawrbox::BatchEntry& b) { return this->isBefore(a, b); });
			// -----------

			// DRAWS ---
			std::vector<rawrbox::Instance> instances = {};
			std::vector<uint32_t> args = {};

			args.reserve(entries.size() * rawrbox::Occlusion::DRAW_ARGS);
			this->_draws.reserve(entries.size());

			for (size_t i = 0; i < entries.size(); i++) {
				rawrbox::BatchEntry& entry = entries[i];
				auto& model = *this->_models[entry.part];

				const rawrbox::BatchPart& part = this->_parts[entry.part];
				const auto& mesh = model.getTemplate();
				const std::span<const rawrbox::Instance> placed = std::span<const rawrbox::Instance>(model.instances()).first(model.getDrawCount());

				if (i == 0 || !this->isSameGroup(entries[i - 1], entry)) this->_groups.push_back({.part = entry.part,
				    .uniforms = entry.shared,
				    .first = static_cast<uint32_t>(i),
				    .count = 0U});

				++this->_groups.back().count;

				const uint32_t first = static_cast<uint32_t>(instances.size());
				for (const rawrbox::Instance& instance : placed) {
					M::batchInstance(instances.emplace_back(instance), entry.mesh.vertex, entry.mesh.pixel);
				}

				args.insert(args.end(), {part.indexCount, static_cast<uint32_t>(placed.size()), part.firstIndex, part.baseVertex, first});

				const bool isInfinite = !mesh.isCullable() || model.getCachedVertexBounds().isInfinite();

				this->_draws.push_back({.bounds = isInfinite ? rawrbox::BBOX{} : model.getInstanceBounds().transform(model.getMatrix()), .infinite = isInfinite});
			}
			// -----------

			// RESIZE ----
			const uint32_t total = static_cast<uint32_t>(instances.size());
			const uint32_t draws = static_cast<uint32_t>(this->_draws.size());
			if (total > rawrbox::MAX_INSTANCES) RAWRBOX_CRITICAL("Too many batched instances {}! Max is {}! Increase RB_RENDER_MAX_INSTANCE_BUFFER_SIZE", total, rawrbox::MAX_INSTANCES);

			if (this->_dataBuffer == nullptr || total > this->_capacity) {
				const uint64_t capacity = std::max(total + 16U, this->_capacity + (this->_capacity / 2U));
				this->createDataBuffer(static_cast<uint32_t>(std::min(capacity, rawrbox::MAX_INSTANCES))); // offset
			}

			if (this->_argsBuffer == nullptr || draws > this->_argsCapacity) this->createArgsBuffer(std::max(draws + 16U, this->_argsCapacity + this->_argsCapacity / 2U));
			//  ---------

			context->UpdateBuffer(this->_dataBuffer, 0, sizeof(rawrbox::Instance) * instances.size(), instances.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
			context->UpdateBuffer(this->_argsBuffer, 0, sizeof(uint32_t) * args.size(), args.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

			// Barrier ----
			rawrbox::BarrierUtils::barrier({{this->_dataBuffer.RawPtr(), Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE},
			    {this->_argsBuffer.RawPtr(), Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_INDIRECT_ARGUMENT, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});
			// ------------
		}

		virtual void bindBuffers() {
			Diligent::IDeviceContext* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			constexpr std::array<uint64_t, 2> offset = {0, 0};
			const std::array<Diligent::IBuffer*, 2> pBuffs = {this->_vbh, rawrbox::InstanceUtils::getIndices()};

			context->SetVertexBuffers(0, 2, pBuffs.data(), offset.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
			context->SetIndexBuffer(this->_ibh, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
		}

		virtual void draw() {
			if (this->_groups.empty()) return;

			Diligent::IDeviceContext* context = rawrbox::RENDERER->context();
			if (context == nullptr) RAWRBOX_CRITICAL("Invalid renderer context");

			const rawrbox::Matrix4x4& viewProj = rawrbox::RENDERER->getPassCamera()->getViewProjMtx();
			this->bindBuffers();

			for (const rawrbox::BatchGroup& group : this->_groups) {
				const uint32_t end = group.first + group.count;

				bool bound = false;
				uint32_t first = group.first;

				while (first < end) {
					if (!this->isVisible(this->_draws[first], viewProj)) {
						++first;
						continue;
					}

					uint32_t last = first + 1U;
					while (last < end && this->isVisible(this->_draws[last], viewProj)) {
						++last;
					}

					Diligent::DRAW_FLAGS flags = Diligent::DRAW_FLAG_VERIFY_ALL;
					if (bound) flags |= Diligent::DRAW_FLAG_DYNAMIC_RESOURCE_BUFFERS_INTACT;

					if (!bound) {
						this->bindGroup(group);
						bound = true;
					}

					Diligent::DrawIndexedIndirectAttribs attribs;
					attribs.pAttribsBuffer = this->_argsBuffer;
					attribs.DrawArgsOffset = static_cast<uint64_t>(first) * rawrbox::Occlusion::DRAW_ARGS * sizeof(uint32_t);
					attribs.DrawArgsStride = rawrbox::Occlusion::DRAW_ARGS * sizeof(uint32_t);
					attribs.DrawCount = last - first;
					attribs.IndexType = Diligent::VT_UINT32;
					attribs.Flags = flags;
					attribs.AttribsBufferStateTransitionMode = Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY;

					context->DrawIndexedIndirect(attribs);
					first = last;
				}
			}
		}
	};
} // namespace rawrbox