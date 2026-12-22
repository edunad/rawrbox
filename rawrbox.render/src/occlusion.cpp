#include <rawrbox/math/utils/math.hpp>
#include <rawrbox/render/cameras/base.hpp>
#include <rawrbox/render/occlusion.hpp>
#include <rawrbox/render/profiler.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/render/utils/barrier.hpp>
#include <rawrbox/render/utils/pipeline.hpp>

#include <DefaultRawMemoryAllocator.hpp>
#include <VariableSizeAllocationsManager.hpp>

#include <algorithm>
#include <bit>

namespace rawrbox {
	// STATIC ---
	Diligent::VariableSizeAllocationsManager Occlusion::_slots(RB_RENDER_MAX_OCCLUSION_MESHES, Diligent::DefaultRawMemoryAllocator::GetAllocator());
	std::mutex Occlusion::_slotLock;
	// -------------

	// PROTECTED ---
	uint32_t Occlusion::getQueueIndex() const {
		if (!this->_recording) RAWRBOX_CRITICAL("Occlusion not recording!");

		const uint32_t index = rawrbox::RenderThreadPool::contextIndex();
		if (index >= this->_lateDraw.size()) RAWRBOX_CRITICAL("Occlusion queue for context '{}' not initialized!", index);

		return index;
	}

	rawrbox::CullConstants Occlusion::getConstants(const rawrbox::Matrix4x4& world, const rawrbox::BBOX& bounds) const {
		const rawrbox::Matrix4x4 clip = rawrbox::RENDERER->getPassCamera()->getViewProjMtx() * world;
		rawrbox::CullConstants constants = {};

		for (uint32_t i = 0; i < constants.clip.size(); i++) {
			constants.clip[i] = {clip[i], clip[4 + i], clip[8 + i], clip[12 + i]};
		}

		constants.center = {(bounds.min + bounds.max) * 0.5F, 0.F};
		constants.extents = {bounds.size * 0.5F, 0.F};
		constants.settings.w = this->getMips();
		constants.hiz = {this->_size.x, this->_size.y, 0U, 0U};

		return constants;
	}

	std::array<uint32_t, Occlusion::DRAW_ARGS> Occlusion::getRecord(const rawrbox::Vector4u& draw) {
		return {draw.x, 0U, draw.y, draw.z, 0U};
	}

	void Occlusion::dispatch(const rawrbox::OcclusionInstances& batch, bool occlusion) {
		const uint32_t groups = rawrbox::MathUtils::divideRound(batch.total, this->CULL_THREADS);
		if (groups > this->CULL_MAX_GROUPS) RAWRBOX_CRITICAL("Too many items to cull ({}), max is {}", batch.total, this->CULL_MAX_GROUPS * this->CULL_THREADS);

		Diligent::IDeviceContext* context = rawrbox::RENDERER->context();
		const uint32_t index = rawrbox::RenderThreadPool::contextIndex();
		const rawrbox::CullVariables& vars = this->_cullVariables[index];

		vars.instances->Set(batch.instances->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
		vars.visibleInstances->Set(batch.visible->GetDefaultView(Diligent::BUFFER_VIEW_UNORDERED_ACCESS));
		vars.visibility->Set(batch.visibility->GetDefaultView(Diligent::BUFFER_VIEW_UNORDERED_ACCESS));
		vars.drawArgs->Set(batch.args->GetDefaultView(Diligent::BUFFER_VIEW_UNORDERED_ACCESS));
		vars.hiz->Set(this->getHiZ());

		rawrbox::CullConstants constants = this->getConstants(batch.matrix, batch.bounds);
		constants.settings.x = batch.total;
		constants.settings.y = occlusion ? 1U : 0U;
		constants.hiz.z = batch.capacity;
		constants.hiz.w = batch.previous;

		vars.constants->SetInlineConstants(&constants, 0, sizeof(rawrbox::CullConstants) / sizeof(uint32_t));

		context->SetPipelineState(this->_cullProgram);
		context->CommitShaderResources(this->_cullBinds[index], occlusion ? Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY : Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

		Diligent::DispatchComputeAttribs attribs;
		attribs.ThreadGroupCountX = groups;
		context->DispatchCompute(attribs);
	}
	// -------------

	Occlusion::~Occlusion() {
		this->_late.clear();
		this->_lateDraw.clear();
		this->_transparentDraw.clear();
		this->_meshQueue.clear();
		this->_instanceQueue.clear();
		this->_mips.clear();

		RAWRBOX_DESTROY(this->_hiz);
		RAWRBOX_DESTROY(this->_depthBind);
		RAWRBOX_DESTROY(this->_reduceBind);
		RAWRBOX_DESTROY(this->_meshBind);
		RAWRBOX_DESTROY(this->_meshes);
		RAWRBOX_DESTROY(this->_visibility);
		RAWRBOX_DESTROY(this->_args);
		this->_cullVariables.clear();
		this->_cullBinds.clear();

		this->_depthReduceProgram = nullptr;
		this->_reduceProgram = nullptr;
		this->_cullProgram = nullptr;
		this->_meshProgram = nullptr;
	}

	void Occlusion::upload(const rawrbox::CameraBase& camera) {
		if (this->_depthReduceProgram != nullptr) RAWRBOX_CRITICAL("Occlusion already uploaded!");

		rawrbox::PipeComputeSettings settings;
		settings.pCS = "culling/hiz.csh";
		settings.resourceType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC;
		settings.macros.AddShaderMacro("REDUCE_THREADS", RB_RENDER_OCCLUSION_THREADS);

		settings.entry = "DepthReduce";
		this->_depthReduceProgram = rawrbox::PipelineUtils::createComputePipeline("Occlusion::DepthReduce", settings);

		settings.entry = "Reduce";
		this->_reduceProgram = rawrbox::PipelineUtils::createComputePipeline("Occlusion::Reduce", settings);

		this->_depthReduceProgram->CreateShaderResourceBinding(&this->_depthBind, true);
		this->_reduceProgram->CreateShaderResourceBinding(&this->_reduceBind, true);
		if (this->_depthBind == nullptr || this->_reduceBind == nullptr) RAWRBOX_CRITICAL("Failed to create occlusion bindings");

		// CULLING ---
		rawrbox::PipeComputeSettings cull;
		cull.pCS = "culling/instance_cull.csh";
		cull.entry = "CullInstances";
		cull.resourceType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE;
		cull.resources = {
		    {Diligent::SHADER_TYPE_COMPUTE, "CullConstants", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC, Diligent::SHADER_VARIABLE_FLAG_INLINE_CONSTANTS},
		    {Diligent::SHADER_TYPE_COMPUTE, "Instances", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC, Diligent::SHADER_VARIABLE_FLAG_NO_DYNAMIC_BUFFERS},
		    {Diligent::SHADER_TYPE_COMPUTE, "VisibleInstances", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC, Diligent::SHADER_VARIABLE_FLAG_NO_DYNAMIC_BUFFERS},
		    {Diligent::SHADER_TYPE_COMPUTE, "Visibility", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC, Diligent::SHADER_VARIABLE_FLAG_NO_DYNAMIC_BUFFERS},
		    {Diligent::SHADER_TYPE_COMPUTE, "DrawArgs", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC, Diligent::SHADER_VARIABLE_FLAG_NO_DYNAMIC_BUFFERS},
		    {Diligent::SHADER_TYPE_COMPUTE, "HiZ", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC}};

		cull.macros.AddShaderMacro("CULL_THREADS", this->CULL_THREADS);
		cull.macros.AddShaderMacro("DRAW_ARGS", this->DRAW_ARGS);
		cull.macros.AddShaderMacro("RECORDS", this->RECORDS);
		cull.macros.AddShaderMacro("FRAME_RECORD", this->FRAME_RECORD);
		cull.macros.AddShaderMacro("EARLY_RECORD", this->EARLY_RECORD);

		this->_cullProgram = rawrbox::PipelineUtils::createComputePipeline("Occlusion::CullInstances", cull);

		rawrbox::PipeComputeSettings meshes;
		meshes.pCS = "culling/instance_cull.csh";
		meshes.entry = "CullMeshes";
		meshes.resourceType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE;
		meshes.resources = {
		    {Diligent::SHADER_TYPE_COMPUTE, "CullConstants", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC, Diligent::SHADER_VARIABLE_FLAG_INLINE_CONSTANTS},
		    {Diligent::SHADER_TYPE_COMPUTE, "HiZ", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_DYNAMIC}};

		meshes.macros.AddShaderMacro("CULL_THREADS", this->CULL_THREADS);
		meshes.macros.AddShaderMacro("DRAW_ARGS", this->DRAW_ARGS);
		meshes.macros.AddShaderMacro("RECORDS", this->RECORDS);
		meshes.macros.AddShaderMacro("FRAME_RECORD", this->FRAME_RECORD);
		meshes.macros.AddShaderMacro("EARLY_RECORD", this->EARLY_RECORD);

		this->_meshProgram = rawrbox::PipelineUtils::createComputePipeline("Occlusion::CullMeshes", meshes);

		const uint32_t contexts = rawrbox::RENDERER->threadPool()->contextCount();

		this->_cullBinds.resize(contexts);
		this->_cullVariables.resize(contexts);
		this->_meshQueue.resize(contexts);
		this->_instanceQueue.resize(contexts);
		this->_lateDraw.resize(contexts);
		this->_transparentDraw.resize(contexts);

		for (uint32_t i = 0; i < contexts; i++) {
			Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding>& bind = this->_cullBinds[i];

			this->_cullProgram->CreateShaderResourceBinding(&bind, true);
			if (bind == nullptr) RAWRBOX_CRITICAL("Failed to create culling binding");

			rawrbox::CullVariables& vars = this->_cullVariables[i];
			vars.constants = bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "CullConstants");
			vars.instances = bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Instances");
			vars.visibleInstances = bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "VisibleInstances");
			vars.visibility = bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Visibility");
			vars.drawArgs = bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "DrawArgs");
			vars.hiz = bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "HiZ");

			if (vars.constants == nullptr || vars.instances == nullptr || vars.visibleInstances == nullptr || vars.visibility == nullptr || vars.drawArgs == nullptr || vars.hiz == nullptr)
				RAWRBOX_CRITICAL("Failed to find culling variables");
		}
		// -----------

		// MESHES ---
		Diligent::IRenderDevice* device = rawrbox::RENDERER->device();

		Diligent::BufferDesc meshesDesc;
		meshesDesc.Name = "RawrBox::Occlusion::Meshes";
		meshesDesc.Usage = Diligent::USAGE_DEFAULT;
		meshesDesc.Mode = Diligent::BUFFER_MODE_STRUCTURED;
		meshesDesc.BindFlags = Diligent::BIND_SHADER_RESOURCE;
		meshesDesc.ElementByteStride = sizeof(rawrbox::OcclusionMesh);
		meshesDesc.Size = static_cast<uint64_t>(RB_RENDER_MAX_OCCLUSION_MESHES) * sizeof(rawrbox::OcclusionMesh);

		Diligent::BufferDesc visibilityDesc;
		visibilityDesc.Name = "RawrBox::Occlusion::Visibility";
		visibilityDesc.Usage = Diligent::USAGE_DEFAULT;
		visibilityDesc.Mode = Diligent::BUFFER_MODE_STRUCTURED;
		visibilityDesc.BindFlags = Diligent::BIND_UNORDERED_ACCESS;
		visibilityDesc.ElementByteStride = sizeof(uint32_t);
		visibilityDesc.Size = static_cast<uint64_t>(RB_RENDER_MAX_OCCLUSION_MESHES) * sizeof(uint32_t);

		Diligent::BufferDesc argsDesc;
		argsDesc.Name = "RawrBox::Occlusion::Args";
		argsDesc.Usage = Diligent::USAGE_DEFAULT;
		argsDesc.Mode = Diligent::BUFFER_MODE_RAW;
		argsDesc.BindFlags = Diligent::BIND_UNORDERED_ACCESS | Diligent::BIND_INDIRECT_DRAW_ARGS;
		argsDesc.ElementByteStride = sizeof(uint32_t);
		argsDesc.Size = static_cast<uint64_t>(RB_RENDER_MAX_OCCLUSION_MESHES) * this->RECORDS * this->DRAW_ARGS * sizeof(uint32_t);

		device->CreateBuffer(meshesDesc, nullptr, &this->_meshes);
		device->CreateBuffer(visibilityDesc, nullptr, &this->_visibility);
		device->CreateBuffer(argsDesc, nullptr, &this->_args);
		if (this->_meshes == nullptr || this->_visibility == nullptr || this->_args == nullptr) RAWRBOX_CRITICAL("Failed to create occlusion buffers");

		rawrbox::BarrierUtils::barrier({{this->_meshes, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE},
		    {this->_visibility, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE},
		    {this->_args, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_INDIRECT_ARGUMENT, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});

		this->_meshProgram->CreateShaderResourceBinding(&this->_meshBind, true);
		if (this->_meshBind == nullptr) RAWRBOX_CRITICAL("Failed to create mesh culling bind");

		Diligent::IShaderResourceVariable* meshesVar = this->_meshBind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Meshes");
		Diligent::IShaderResourceVariable* visibilityVar = this->_meshBind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Visibility");
		Diligent::IShaderResourceVariable* argsVar = this->_meshBind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "DrawArgs");

		if (meshesVar == nullptr || visibilityVar == nullptr || argsVar == nullptr) RAWRBOX_CRITICAL("Failed to get mesh culling vars");

		meshesVar->Set(this->_meshes->GetDefaultView(Diligent::BUFFER_VIEW_SHADER_RESOURCE));
		visibilityVar->Set(this->_visibility->GetDefaultView(Diligent::BUFFER_VIEW_UNORDERED_ACCESS));
		argsVar->Set(this->_args->GetDefaultView(Diligent::BUFFER_VIEW_UNORDERED_ACCESS));
		// -----------

		this->resize(camera.getRenderTarget()->getSize());
		this->_logger->info("Initializing");
	}

	void Occlusion::resize(const rawrbox::Vector2u& size) {
		// HI-Z  ----
		this->_mips.clear();
		RAWRBOX_DESTROY(this->_hiz);

		const uint32_t width = std::max(size.x >> 1U, 1U);
		const uint32_t height = std::max(size.y >> 1U, 1U);

		Diligent::TextureDesc desc;
		desc.Name = "RawrBox::Occlusion::HiZ";
		desc.Type = Diligent::RESOURCE_DIM_TEX_2D;
		desc.Width = width;
		desc.Height = height;
		desc.MipLevels = static_cast<uint32_t>(std::bit_width(std::max(width, height)));
		desc.Format = Diligent::TEX_FORMAT_R32_FLOAT;
		desc.BindFlags = Diligent::BIND_SHADER_RESOURCE | Diligent::BIND_UNORDERED_ACCESS;
		desc.Usage = Diligent::USAGE_DEFAULT;

		rawrbox::RENDERER->device()->CreateTexture(desc, nullptr, &this->_hiz);
		if (this->_hiz == nullptr) RAWRBOX_CRITICAL("Failed to create hi-z texture");

		for (uint32_t mip = 0; mip < desc.MipLevels; mip++) {
			Diligent::TextureViewDesc view;

			view.ViewType = Diligent::TEXTURE_VIEW_UNORDERED_ACCESS;
			view.TextureDim = Diligent::RESOURCE_DIM_TEX_2D;
			view.MostDetailedMip = mip;
			view.NumMipLevels = 1;

			Diligent::RefCntAutoPtr<Diligent::ITextureView>& handle = this->_mips.emplace_back();
			this->_hiz->CreateView(view, &handle);

			if (handle == nullptr) RAWRBOX_CRITICAL("Failed to create hi-z mip {} view", mip);
		}

		this->_size = size;
		this->_built = false;
		// -----------
	}

	// SLOTS ---
	uint32_t Occlusion::allocateSlots(uint32_t count) {
		if (count == 0) return Occlusion::NO_SLOT;
		std::lock_guard<std::mutex> lock(Occlusion::_slotLock);

		const Diligent::VariableSizeAllocationsManager::Allocation allocation = Occlusion::_slots.Allocate(count, 1U);
		if (!allocation.IsValid()) return Occlusion::NO_SLOT;

		return static_cast<uint32_t>(allocation.UnalignedOffset);
	}

	void Occlusion::freeSlots(uint32_t slot, uint32_t count) {
		std::lock_guard<std::mutex> lock(Occlusion::_slotLock);
		Occlusion::_slots.Free(slot, count);
	}
	// -------------

	// PASSES ---
	void Occlusion::begin() {
		for (size_t i = 0; i < this->_lateDraw.size(); i++) {
			this->_meshQueue[i].clear();
			this->_instanceQueue[i].clear();
			this->_lateDraw[i].clear();
			this->_transparentDraw[i].clear();
		}

		this->_recording = this->_enabled;
	}

	void Occlusion::end(const rawrbox::CameraBase& camera) {
		this->_recording = false;
		this->_late.clear();

		// QUEUES ---
		for (const std::vector<rawrbox::OcclusionDraw*>& queue : this->_lateDraw) {
			for (rawrbox::OcclusionDraw* draw : queue) {
				this->_late.push_back({.draw = draw, .transparent = false});
			}
		}

		for (const std::vector<rawrbox::OcclusionDraw*>& queue : this->_transparentDraw) {
			for (rawrbox::OcclusionDraw* draw : queue) {
				this->_late.push_back({.draw = draw, .transparent = true});
			}
		}
		// -----------

		if (this->_late.empty()) return;
		RAWRBOX_RENDER_ZONE("Occlusion::end");

		Diligent::IDeviceContext* context = rawrbox::RENDERER->context();
		uint32_t meshes = 0;

		for (const std::vector<rawrbox::OcclusionMesh>& queue : this->_meshQueue) {
			meshes += static_cast<uint32_t>(queue.size());
		}

		if (meshes > RB_RENDER_MAX_OCCLUSION_MESHES) RAWRBOX_CRITICAL("Too many occluded meshes -> {}! Max is {}", meshes, RB_RENDER_MAX_OCCLUSION_MESHES);

		// UPLOAD ---
		this->_barriers.clear();
		if (meshes != 0) this->_barriers.emplace_back(this->_meshes, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_COPY_DEST, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);

		for (const std::vector<rawrbox::OcclusionInstances>& queue : this->_instanceQueue) {
			for (const rawrbox::OcclusionInstances& batch : queue) {
				this->_barriers.emplace_back(batch.args, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_COPY_DEST, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
			}
		}

		context->TransitionResourceStates(static_cast<uint32_t>(this->_barriers.size()), this->_barriers.data());
		uint64_t offset = 0;

		for (const std::vector<rawrbox::OcclusionMesh>& queue : this->_meshQueue) {
			if (queue.empty()) continue;

			const uint64_t size = queue.size() * sizeof(rawrbox::OcclusionMesh);
			context->UpdateBuffer(this->_meshes, offset, size, queue.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
			offset += size;
		}

		for (const std::vector<rawrbox::OcclusionInstances>& queue : this->_instanceQueue) {
			for (const rawrbox::OcclusionInstances& batch : queue) {
				const std::array<uint32_t, rawrbox::Occlusion::DRAW_ARGS> record = this->getRecord(batch.draw);

				std::array<uint32_t, rawrbox::Occlusion::RECORDS * rawrbox::Occlusion::DRAW_ARGS> records = {};
				for (uint32_t index = 0; index < rawrbox::Occlusion::RECORDS; index++) {
					std::ranges::copy(record, records.begin() + (index * rawrbox::Occlusion::DRAW_ARGS));
				}

				context->UpdateBuffer(batch.args, 0, sizeof(records), records.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY); // All records in one copy
			}
		}
		// -----------

		// REGEN HI-Z ---
		const bool culling = meshes != 0 || std::ranges::any_of(this->_instanceQueue, [](const std::vector<rawrbox::OcclusionInstances>& queue) { return !queue.empty(); });
#ifdef _DEBUG
		const bool frozen = camera.isCullFrozen();
		const bool rebuild = !frozen || !this->_frozen || !this->_built;
		this->_frozen = frozen;
#else
		constexpr bool rebuild = true;
#endif

		if (culling && rebuild) {
			RAWRBOX_RENDER_ZONE("Occlusion::hiz");

			for (uint32_t mip = 0; mip < this->_mips.size(); mip++) {
				Diligent::IShaderResourceBinding* bind = mip == 0 ? this->_depthBind.RawPtr() : this->_reduceBind.RawPtr();
				if (mip == 0) {
					bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Depth")->Set(camera.getDepth());
				} else {
					bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Source")->Set(this->_mips[mip - 1]);
				}

				bind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Target")->Set(this->_mips[mip]);

				context->SetPipelineState(mip == 0 ? this->_depthReduceProgram : this->_reduceProgram);
				context->CommitShaderResources(bind, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

				Diligent::DispatchComputeAttribs attribs;
				attribs.ThreadGroupCountX = rawrbox::MathUtils::divideRound(std::max(this->_size.x >> (mip + 1U), 1U), RB_RENDER_OCCLUSION_THREADS);
				attribs.ThreadGroupCountY = rawrbox::MathUtils::divideRound(std::max(this->_size.y >> (mip + 1U), 1U), RB_RENDER_OCCLUSION_THREADS);
				context->DispatchCompute(attribs);
			}

			this->_built = true;
		}
		// -----------

		// CULL ---
		this->_barriers.clear();
		this->_barriers.emplace_back(this->_hiz, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);

		if (meshes != 0) {
			this->_barriers.emplace_back(this->_meshes, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
			this->_barriers.emplace_back(this->_visibility, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
			this->_barriers.emplace_back(this->_args, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
		}

		for (const std::vector<rawrbox::OcclusionInstances>& queue : this->_instanceQueue) {
			for (const rawrbox::OcclusionInstances& batch : queue) {
				this->_barriers.emplace_back(batch.instances, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
				this->_barriers.emplace_back(batch.visibility, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
				this->_barriers.emplace_back(batch.visible, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
				this->_barriers.emplace_back(batch.args, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
			}
		}

		context->TransitionResourceStates(static_cast<uint32_t>(this->_barriers.size()), this->_barriers.data());

		if (meshes != 0) {
			rawrbox::CullConstants constants = this->getConstants({}, {{-1.F, -1.F, -1.F}, {1.F, 1.F, 1.F}, {2.F, 2.F, 2.F}});
			constants.settings.x = meshes;

			this->_meshBind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "HiZ")->Set(this->getHiZ());
			this->_meshBind->GetVariableByName(Diligent::SHADER_TYPE_COMPUTE, "CullConstants")->SetInlineConstants(&constants, 0, sizeof(rawrbox::CullConstants) / sizeof(uint32_t));

			context->SetPipelineState(this->_meshProgram);
			context->CommitShaderResources(this->_meshBind, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);

			Diligent::DispatchComputeAttribs attribs;
			attribs.ThreadGroupCountX = rawrbox::MathUtils::divideRound(meshes, this->CULL_THREADS);
			context->DispatchCompute(attribs);
		}

		for (const std::vector<rawrbox::OcclusionInstances>& queue : this->_instanceQueue) {
			for (const rawrbox::OcclusionInstances& batch : queue) {
				this->dispatch(batch, true);
			}
		}

		this->_barriers.clear();
		if (meshes != 0) this->_barriers.emplace_back(this->_args, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_INDIRECT_ARGUMENT, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);

		for (const std::vector<rawrbox::OcclusionInstances>& queue : this->_instanceQueue) {
			for (const rawrbox::OcclusionInstances& batch : queue) {
				this->_barriers.emplace_back(batch.visible, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_VERTEX_BUFFER, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
				this->_barriers.emplace_back(batch.args, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_INDIRECT_ARGUMENT, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
			}
		}

		context->TransitionResourceStates(static_cast<uint32_t>(this->_barriers.size()), this->_barriers.data());
		// -----------

		// LATE PASS ----
		rawrbox::TextureRender* target = camera.getRenderTarget();
		target->startRecord(false);

		rawrbox::RENDERER->parallelRender(static_cast<uint32_t>(this->_late.size()), [this](Diligent::IDeviceContext& /*context*/, uint32_t first, uint32_t last) {
			for (uint32_t i = first; i < last; i++) {
				const rawrbox::OcclusionLateDraw& late = this->_late[i];

				if (late.transparent) {
					late.draw->drawTransparent();
				} else {
					late.draw->drawLate();
				}
			} }, {}, RB_RENDER_MIN_LATE_DRAWS);

		target->stopRecord();
		// -----------
	}

	void Occlusion::queue(rawrbox::OcclusionDraw& draw) {
		this->_lateDraw[this->getQueueIndex()].push_back(&draw);
	}

	void Occlusion::queueTransparent(rawrbox::OcclusionDraw& draw) {
		this->_transparentDraw[this->getQueueIndex()].push_back(&draw);
	}

	void Occlusion::queue(const rawrbox::OcclusionMesh& mesh) {
		this->_meshQueue[this->getQueueIndex()].push_back(mesh);
	}

	void Occlusion::queue(const rawrbox::OcclusionInstances& batch) {
		this->_instanceQueue[this->getQueueIndex()].push_back(batch);
	}

	void Occlusion::cull(const rawrbox::OcclusionInstances& batch) {
		const std::array<uint32_t, rawrbox::Occlusion::DRAW_ARGS> record = this->getRecord(batch.draw);

		rawrbox::RENDERER->context()->UpdateBuffer(batch.args, this->FRAME_RECORD * sizeof(record), sizeof(record), record.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
		this->dispatch(batch, false);
	}

	void Occlusion::prepareParallel(Diligent::IDeviceContext& context) {
		if (this->_hiz == nullptr || this->_hiz->GetState() == Diligent::RESOURCE_STATE_SHADER_RESOURCE) return;

		Diligent::StateTransitionDesc barrier = {this->_hiz, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE};
		context.TransitionResourceStates(1, &barrier);
	}
	// -------------

	bool Occlusion::isRecording() const { return this->_recording; }

	Diligent::ITextureView* Occlusion::getHiZ() const {
		if (this->_hiz == nullptr) return nullptr;
		return this->_hiz->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE);
	}

	const rawrbox::Vector2u& Occlusion::getSize() const { return this->_size; }
	uint32_t Occlusion::getMips() const { return this->_built ? static_cast<uint32_t>(this->_mips.size()) : 0U; }
	Diligent::IBuffer* Occlusion::getArgs() const { return this->_args; }

	void Occlusion::setEnabled(bool enabled) { this->_enabled = enabled; }
	bool Occlusion::isEnabled() const { return this->_enabled; }
} // namespace rawrbox