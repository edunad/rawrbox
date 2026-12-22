#include <rawrbox/render/models/vertex.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/render/utils/pipeline.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <magic_enum/magic_enum.hpp>

#include <ArchiverFactoryLoader.h>
#include <fmt/color.h>

template <>
struct magic_enum::customize::enum_range<Diligent::SHADER_TYPE> {
	static constexpr bool is_flags = true;
};

namespace rawrbox {
	// STATICS ------
	// PRIVATE ----
	std::unordered_map<std::string, Diligent::RefCntAutoPtr<Diligent::IPipelineState>> PipelineUtils::_pipelines = {};
	std::unordered_map<std::string, Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding>> PipelineUtils::_binds = {};
	std::unordered_map<std::string, Diligent::RefCntAutoPtr<Diligent::IShader>> PipelineUtils::_shaders = {};
	std::unordered_map<uint32_t, Diligent::RefCntAutoPtr<Diligent::ISampler>> PipelineUtils::_samplers = {};

	std::vector<std::pair<Diligent::IPipelineState*, std::string>> PipelineUtils::_compiling = {};
	size_t PipelineUtils::_compilingTotal = 0;
	std::unordered_map<Diligent::SHADER_TYPE, Diligent::ShaderMacroHelper> PipelineUtils::_globalMacros = {};

	Diligent::RefCntAutoPtr<Diligent::IRenderStateCache> PipelineUtils::_stateCache;
	Diligent::RefCntAutoPtr<Diligent::IPipelineStateCache> PipelineUtils::_psoCache;

	std::filesystem::path PipelineUtils::_stateCachePath;
	std::filesystem::path PipelineUtils::_psoCachePath;

	std::unique_ptr<rawrbox::Logger> PipelineUtils::_logger = std::make_unique<rawrbox::Logger>("RawrBox-Pipeline");
	// -------------

	// PUBLIC ----
	Diligent::ISampler* PipelineUtils::defaultSampler = nullptr;
	bool PipelineUtils::initialized = false;
	// -----------------

	// PRIVATE ----
	Diligent::RefCntAutoPtr<Diligent::IDataBlob> PipelineUtils::loadCache(const std::filesystem::path& path) {
		if (!std::filesystem::exists(path)) return {};

		const std::string rawStr = path.generic_string();
		Diligent::FileWrapper CacheDataFile(rawStr.c_str());

		Diligent::RefCntAutoPtr<Diligent::DataBlobImpl> pCacheData = Diligent::DataBlobImpl::Create();
		if (!CacheDataFile->Read(pCacheData)) return {};

		PipelineUtils::_logger->debug("Loaded pipeline cache from '{}'", rawStr);
		return pCacheData;
	}

	void PipelineUtils::saveCache(const std::filesystem::path& path, const Diligent::IDataBlob& data) {
		const std::string rawStr = path.generic_string();
		Diligent::FileWrapper CacheDataFile{rawStr.c_str(), Diligent::EFileAccessMode::Overwrite};

		if (CacheDataFile->Write(data.GetConstDataPtr(), data.GetSize())) {
			PipelineUtils::_logger->debug("Saved pipeline cache to '{}'", rawStr);
		} else {
			PipelineUtils::_logger->error("Failed to save pipeline cache to '{}'", rawStr);
		}
	}
	// -----------------

	void PipelineUtils::init(Diligent::IRenderDevice& device) {
		if (PipelineUtils::initialized) return;
		PipelineUtils::_logger->info("Initializing pipeline utils");

		constexpr uint32_t id = Diligent::TEXTURE_ADDRESS_WRAP << 6 | Diligent::TEXTURE_ADDRESS_WRAP << 3 | Diligent::TEXTURE_ADDRESS_WRAP;
		constexpr Diligent::SamplerDesc desc{
		    Diligent::FILTER_TYPE_POINT, Diligent::FILTER_TYPE_POINT, Diligent::FILTER_TYPE_POINT,
		    Diligent::TEXTURE_ADDRESS_WRAP, Diligent::TEXTURE_ADDRESS_WRAP, Diligent::TEXTURE_ADDRESS_WRAP};

		PipelineUtils::defaultSampler = PipelineUtils::registerSampler(id, desc);

		// Initialize pipeline cache -----
		Diligent::RenderStateCacheCreateInfo CacheCI;
		CacheCI.pDevice = &device;
		CacheCI.pArchiverFactory = Diligent::LoadAndGetArchiverFactory();
		CacheCI.LogLevel = Diligent::RENDER_STATE_CACHE_LOG_LEVEL_DISABLED;

		Diligent::CreateRenderStateCache(CacheCI, &PipelineUtils::_stateCache);
		if (PipelineUtils::_stateCache == nullptr) RAWRBOX_CRITICAL("Failed to initialize PSO shader cache");
		// -------------------------

		// Load cache -----
		const std::filesystem::path cacheRoot = ".shader";
		if (!std::filesystem::exists(cacheRoot)) {
			std::filesystem::create_directory(cacheRoot);
		}

#ifdef _DEBUG
		PipelineUtils::_stateCachePath = cacheRoot / fmt::format("{}_d.bin", magic_enum::enum_name(rawrbox::RENDERER->getRenderType()));
		PipelineUtils::_psoCachePath = cacheRoot / fmt::format("{}_pso_d.bin", magic_enum::enum_name(rawrbox::RENDERER->getRenderType()));
#else
		PipelineUtils::_stateCachePath = cacheRoot / fmt::format("{}_r.bin", magic_enum::enum_name(rawrbox::RENDERER->getRenderType()));
		PipelineUtils::_psoCachePath = cacheRoot / fmt::format("{}_pso_r.bin", magic_enum::enum_name(rawrbox::RENDERER->getRenderType()));
#endif

		const Diligent::RefCntAutoPtr<Diligent::IDataBlob> pCacheData = PipelineUtils::loadCache(PipelineUtils::_stateCachePath);
		if (pCacheData != nullptr) PipelineUtils::_stateCache->Load(pCacheData);

		Diligent::PipelineStateCacheCreateInfo PSOCacheCI;
		PSOCacheCI.Desc.Name = "RawrBox::PSOCache";

		const Diligent::RefCntAutoPtr<Diligent::IDataBlob> pPSOCacheData = PipelineUtils::loadCache(PipelineUtils::_psoCachePath);
		if (pPSOCacheData != nullptr) {
			PSOCacheCI.pCacheData = pPSOCacheData->GetConstDataPtr();
			PSOCacheCI.CacheDataSize = static_cast<Diligent::Uint32>(pPSOCacheData->GetSize());
		}

		device.CreatePipelineStateCache(PSOCacheCI, &PipelineUtils::_psoCache);
		// ------------------

		PipelineUtils::initialized = true;
	}

	void PipelineUtils::shutdown() {
		// Save cache -----
		Diligent::RefCntAutoPtr<Diligent::IDataBlob> pCacheData;
		const bool write = PipelineUtils::_stateCache->WriteToBlob(0, &pCacheData);
		if (write && pCacheData != nullptr) PipelineUtils::saveCache(PipelineUtils::_stateCachePath, *pCacheData);

		Diligent::RefCntAutoPtr<Diligent::IDataBlob> pPSOCacheData;
		if (PipelineUtils::_psoCache != nullptr) PipelineUtils::_psoCache->GetData(&pPSOCacheData);
		if (pPSOCacheData != nullptr) PipelineUtils::saveCache(PipelineUtils::_psoCachePath, *pPSOCacheData);
		// ------

		PipelineUtils::_compiling.clear();
		PipelineUtils::_compilingTotal = 0;

		PipelineUtils::_pipelines.clear();
		PipelineUtils::_binds.clear();
		PipelineUtils::_shaders.clear();
		PipelineUtils::_samplers.clear();
		PipelineUtils::_globalMacros.clear();

		RAWRBOX_DESTROY(PipelineUtils::_psoCache);
		RAWRBOX_DESTROY(PipelineUtils::_stateCache);

		PipelineUtils::_logger.reset();

		PipelineUtils::defaultSampler = nullptr;
		PipelineUtils::initialized = false;
	}

	// ASYNC COMPILE ---
	bool PipelineUtils::isCompiling() {
		std::erase_if(PipelineUtils::_compiling, [](const auto& pipe) {
			const Diligent::PIPELINE_STATE_STATUS status = pipe.first->GetStatus();
			if (status == Diligent::PIPELINE_STATE_STATUS_FAILED) RAWRBOX_CRITICAL("Failed to compile pipeline '{}'", pipe.second);

			return status == Diligent::PIPELINE_STATE_STATUS_READY;
		});

		if (PipelineUtils::_compiling.empty()) PipelineUtils::_compilingTotal = 0;
		return !PipelineUtils::_compiling.empty();
	}

	float PipelineUtils::getCompileProgress() {
		if (PipelineUtils::_compilingTotal == 0) return 1.F;
		return 1.F - static_cast<float>(PipelineUtils::_compiling.size()) / static_cast<float>(PipelineUtils::_compilingTotal);
	}

	std::string PipelineUtils::getCompilingName() {
		if (PipelineUtils::_compiling.empty()) return "";
		return PipelineUtils::_compiling.front().second;
	}

	void PipelineUtils::waitCompiling() {
		for (const std::pair<Diligent::IPipelineState*, std::string>& pipe : PipelineUtils::_compiling) {
			if (pipe.first->GetStatus(true) != Diligent::PIPELINE_STATE_STATUS_READY)
				RAWRBOX_CRITICAL("Failed to compile pipeline '{}'", pipe.second);
		}

		PipelineUtils::_compiling.clear();
		PipelineUtils::_compilingTotal = 0;
	}
	// ------

	Diligent::ISampler* PipelineUtils::registerSampler(uint32_t id, Diligent::SamplerDesc desc) {
		const auto& fnd = PipelineUtils::_samplers.find(id);
		if (fnd != PipelineUtils::_samplers.end()) {
			return fnd->second;
		}

		Diligent::RefCntAutoPtr<Diligent::ISampler> sampler;
		rawrbox::RENDERER->device()->CreateSampler(desc, &sampler);

		PipelineUtils::_samplers[id] = std::move(sampler);
		return PipelineUtils::_samplers[id];
	}

	Diligent::IShader* PipelineUtils::compileShader(const std::string& name, Diligent::SHADER_TYPE type, const Diligent::ShaderMacroHelper& macros, const std::string& entry) {
		if (name.empty()) return nullptr;

		Diligent::ShaderMacroHelper helper = PipelineUtils::_globalMacros[type] + macros;
		Diligent::ShaderMacroArray macroArray = helper;

		std::string id = fmt::format("{}:{}-{}", name, entry, magic_enum::enum_name(type));
		for (uint32_t i = 0; i < macroArray.Count; i++) {
			id += fmt::format("|{}={}", macroArray.Elements[i].Name, macroArray.Elements[i].Definition);
		}

		const auto& fnd = PipelineUtils::_shaders.find(id);
		if (fnd != PipelineUtils::_shaders.end()) {
			return fnd->second;
		}

		Diligent::ShaderCreateInfo ShaderCI;
		ShaderCI.SourceLanguage = Diligent::SHADER_SOURCE_LANGUAGE_HLSL;
		ShaderCI.pShaderSourceStreamFactory = rawrbox::SHADER_FACTORY;
		ShaderCI.CompileFlags = Diligent::SHADER_COMPILE_FLAG_ENABLE_UNBOUNDED_ARRAYS | Diligent::SHADER_COMPILE_FLAG_ASYNCHRONOUS;
		ShaderCI.GLSLExtensions = "#extension GL_EXT_nonuniform_qualifier : require\n";
		ShaderCI.ShaderCompiler = Diligent::SHADER_COMPILER_DXC;

		const std::string shaderPath = rawrbox::VFS::normalize(name);
		const std::string shaderName = fmt::format("RawrBox::SHADER::{}::{}", name, entry);

		ShaderCI.Desc.ShaderType = type;
		ShaderCI.Desc.UseCombinedTextureSamplers = false;
		ShaderCI.EntryPoint = entry.c_str();
		ShaderCI.FilePath = shaderPath.c_str();
		ShaderCI.Desc.Name = shaderName.c_str();
		ShaderCI.Macros = helper;

		Diligent::RefCntAutoPtr<Diligent::IShader> shader;
		PipelineUtils::_stateCache->CreateShader(ShaderCI, &shader);

		const std::string label = entry == "main" ? name : fmt::format("{}::{}", name, entry);
		if (shader != nullptr) {
			if (shader->GetStatus() == Diligent::SHADER_STATUS_READY) {
				PipelineUtils::_logger->info("Shader '{}' {}", fmt::styled(label, fmt::fg(fmt::color::coral)), fmt::styled(" [✓ OK]", fmt::fg(fmt::color::green_yellow)));
			} else {
				PipelineUtils::_logger->info("Shader '{}' {}", fmt::styled(label, fmt::fg(fmt::color::coral)), fmt::styled(" [⧗ COMPILING]", fmt::fg(fmt::color::yellow)));
			}
		} else {
			RAWRBOX_CRITICAL("Shader '{}' {}", fmt::styled(label, fmt::fg(fmt::color::coral)), fmt::styled(" [✖ FAILED]", fmt::fg(fmt::color::red)));
		}

		if (shader == nullptr) RAWRBOX_CRITICAL("Failed to compile shader '{}'", label);
		PipelineUtils::_shaders[id] = std::move(shader);
		return PipelineUtils::_shaders[id];
	}

	std::vector<Diligent::ImmutableSamplerDesc> PipelineUtils::compileSamplers(const std::vector<rawrbox::PipeSampler>& samplers) {
		std::vector<Diligent::ImmutableSamplerDesc> ret = {};
		if (samplers.empty()) return ret;

		Diligent::SamplerDesc SamLinearClampDesc{
		    Diligent::FILTER_TYPE_POINT, Diligent::FILTER_TYPE_POINT, Diligent::FILTER_TYPE_POINT,
		    Diligent::TEXTURE_ADDRESS_WRAP, Diligent::TEXTURE_ADDRESS_WRAP, Diligent::TEXTURE_ADDRESS_WRAP};

		for (const rawrbox::PipeSampler& sampler : samplers) {
			ret.emplace_back(sampler.type, sampler.name.c_str(), SamLinearClampDesc);
		}

		return ret;
	}

	Diligent::IPipelineState* PipelineUtils::createComputePipeline(const std::string& name, rawrbox::PipeComputeSettings settings) {
		if (settings.pCS.empty()) RAWRBOX_CRITICAL("Failed to create shader {}, pCS shader cannot be empty!", name);

		const auto& fnd = PipelineUtils::_pipelines.find(name);
		if (fnd != PipelineUtils::_pipelines.end()) return fnd->second;

		Diligent::RefCntAutoPtr<Diligent::IPipelineState> pipe;

		Diligent::ComputePipelineStateCreateInfo PSOCreateInfo;
		std::string pipeName = fmt::format("RawrBox::COMPUTE::{}", name);

		Diligent::PipelineStateDesc& PSODesc = PSOCreateInfo.PSODesc;
		PSODesc.Name = pipeName.c_str();
		PSODesc.PipelineType = Diligent::PIPELINE_TYPE_COMPUTE;
		PSODesc.ResourceLayout.DefaultVariableType = settings.resourceType;

		if (!settings.signatures.empty()) {
			PSOCreateInfo.ppResourceSignatures = settings.signatures.data();
			PSOCreateInfo.ResourceSignaturesCount = static_cast<uint32_t>(settings.signatures.size());
		}

		if (!settings.resources.empty()) {
			PSODesc.ResourceLayout.Variables = settings.resources.data();
			PSODesc.ResourceLayout.NumVariables = static_cast<uint32_t>(settings.resources.size());
		}

		PSOCreateInfo.pCS = rawrbox::PipelineUtils::compileShader(settings.pCS, Diligent::SHADER_TYPE_COMPUTE, settings.macros, settings.entry);
		PSOCreateInfo.Flags = Diligent::PSO_CREATE_FLAG_ASYNCHRONOUS;
		PSOCreateInfo.pPSOCache = PipelineUtils::_psoCache;

		PipelineUtils::_stateCache->CreateComputePipelineState(PSOCreateInfo, &pipe);
		if (pipe == nullptr) RAWRBOX_CRITICAL("Failed to create pipeline '{}'", name);

		PipelineUtils::_compiling.emplace_back(pipe, name);
		PipelineUtils::_compilingTotal++;

		if (settings.signatures.empty()) PipelineUtils::waitCompiling(); // Static variables & binds need compiled
		if (settings.signatures.empty()) {
			for (rawrbox::PipeUniforms& uni : settings.uniforms) {
				if (uni.uniform == nullptr) continue;
				Diligent::IShaderResourceVariable* var = pipe->GetStaticVariableByName(uni.type, uni.name.c_str());

				if (var == nullptr) RAWRBOX_CRITICAL("Failed to create pipeline '{}', could not find variable '{}' on '{}'", name, uni.name, magic_enum::enum_name(uni.type));
				var->Set(uni.uniform);
			}
		}

		// Bind ----
		if (!settings.bind.empty() && settings.signatures.empty()) {
			pipe->CreateShaderResourceBinding(&PipelineUtils::_binds[settings.bind], true);
		}
		//-----

		PipelineUtils::_pipelines[name] = std::move(pipe);
		return PipelineUtils::_pipelines[name];
	}

	Diligent::IPipelineState* PipelineUtils::createPipeline(const std::string& name, rawrbox::PipeSettings settings) {
		const auto& fnd = PipelineUtils::_pipelines.find(name);
		if (fnd != PipelineUtils::_pipelines.end()) return fnd->second;

		const Diligent::SwapChainDesc& desc = rawrbox::RENDERER->swapChain()->GetDesc();

		Diligent::RefCntAutoPtr<Diligent::IPipelineState> pipe;
		std::string pipeName = fmt::format("RawrBox::{}", name);

		// Create pipe info ----
		Diligent::GraphicsPipelineStateCreateInfo info;
		info.PSODesc.Name = pipeName.c_str();
		info.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;
		info.PSODesc.ResourceLayout.DefaultVariableType = settings.resourceType;
		info.GraphicsPipeline.NumRenderTargets = settings.renderTargets;
		info.GraphicsPipeline.NumViewports = settings.viewports;

		info.GraphicsPipeline.PrimitiveTopology = settings.topology;
		info.GraphicsPipeline.RasterizerDesc.CullMode = settings.cull;
		info.GraphicsPipeline.DepthStencilDesc.DepthEnable = settings.depth != Diligent::COMPARISON_FUNC_UNKNOWN;
		info.GraphicsPipeline.DepthStencilDesc.DepthFunc = settings.depth;
		info.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = settings.depthWrite;
		info.GraphicsPipeline.RasterizerDesc.ScissorEnable = settings.scissors;
		info.GraphicsPipeline.RasterizerDesc.FillMode = settings.fill;

		if (!settings.signatures.empty()) {
			info.ppResourceSignatures = settings.signatures.data();
			info.ResourceSignaturesCount = static_cast<uint32_t>(settings.signatures.size());
		}

		if (settings.depthFormat) {
			info.GraphicsPipeline.DSVFormat = desc.DepthBufferFormat;
		}

		// When using render pass, renderTargets must be 0 and Depth unknown
		if (settings.renderPass.pass != nullptr) {
			info.GraphicsPipeline.pRenderPass = settings.renderPass.pass;
			info.GraphicsPipeline.SubpassIndex = settings.renderPass.index;
			info.GraphicsPipeline.NumRenderTargets = 0;
		} else {
			for (size_t i = 0; i < settings.renderTargets; i++) {
				info.GraphicsPipeline.RTVFormats[i] = settings.renderTargetFormat == Diligent::TEX_FORMAT_UNKNOWN ? desc.ColorBufferFormat : settings.renderTargetFormat;
			}
		}

		if (settings.blending.src != Diligent::BLEND_FACTOR_UNDEFINED && settings.blending.dest != Diligent::BLEND_FACTOR_UNDEFINED) {
			Diligent::BlendStateDesc BlendState;
			BlendState.RenderTargets[0].BlendEnable = true;
			BlendState.RenderTargets[0].SrcBlend = settings.blending.src;
			BlendState.RenderTargets[0].DestBlend = settings.blending.dest;
			BlendState.RenderTargets[0].SrcBlendAlpha = Diligent::BLEND_FACTOR_ONE; // Transparency support
			BlendState.RenderTargets[0].DestBlendAlpha = Diligent::BLEND_FACTOR_ONE;

			info.GraphicsPipeline.BlendDesc = BlendState;
		}

		const bool independent = !settings.targetMasks.empty() && rawrbox::RENDERER->device()->GetDeviceInfo().Features.IndependentBlend == Diligent::DEVICE_FEATURE_STATE_ENABLED;
		if (independent) {
			info.GraphicsPipeline.BlendDesc.IndependentBlendEnable = true;
			for (size_t i = 1; i < settings.renderTargets; i++) {
				info.GraphicsPipeline.BlendDesc.RenderTargets[i] = info.GraphicsPipeline.BlendDesc.RenderTargets[0];
			}
		}

		for (size_t i = 0; i < settings.renderTargets; i++) {
			info.GraphicsPipeline.BlendDesc.RenderTargets[i].RenderTargetWriteMask = independent && i < settings.targetMasks.size() ? settings.targetMasks[i] : settings.colorMask;
		}
		// -----

		// SHADERS ----
		info.pVS = rawrbox::PipelineUtils::compileShader(settings.pVS, Diligent::SHADER_TYPE_VERTEX, settings.macros);
		info.pPS = rawrbox::PipelineUtils::compileShader(settings.pPS, Diligent::SHADER_TYPE_PIXEL, settings.macros, settings.psEntry);
		info.pGS = rawrbox::PipelineUtils::compileShader(settings.pGS, Diligent::SHADER_TYPE_GEOMETRY, settings.macros);
		// -------------

		// Layout
		if (!settings.layout.empty()) {
			info.GraphicsPipeline.InputLayout.LayoutElements = settings.layout.data();
			info.GraphicsPipeline.InputLayout.NumElements = static_cast<uint32_t>(settings.layout.size());
		}
		// ----

		// Resources ----
		std::vector<Diligent::ImmutableSamplerDesc> samplers = PipelineUtils::compileSamplers(settings.immutableSamplers);
		if (!settings.resources.empty()) {
			info.PSODesc.ResourceLayout.Variables = settings.resources.data();
			info.PSODesc.ResourceLayout.NumVariables = static_cast<uint32_t>(settings.resources.size());

			if (!samplers.empty()) {
				info.PSODesc.ResourceLayout.ImmutableSamplers = samplers.data();
				info.PSODesc.ResourceLayout.NumImmutableSamplers = static_cast<uint32_t>(samplers.size());
			}
		}

		// ---------------------
		info.Flags = Diligent::PSO_CREATE_FLAG_ASYNCHRONOUS;
		info.pPSOCache = PipelineUtils::_psoCache;

		PipelineUtils::_stateCache->CreateGraphicsPipelineState(info, &pipe);
		if (pipe == nullptr) RAWRBOX_CRITICAL("Failed to create pipeline '{}'", name);

		PipelineUtils::_compiling.emplace_back(pipe, name);
		PipelineUtils::_compilingTotal++;

		if (settings.signatures.empty()) PipelineUtils::waitCompiling(); //  Static variables & binds need compiled
		if (settings.signatures.empty()) {
			for (rawrbox::PipeUniforms& uni : settings.uniforms) {
				if (uni.uniform == nullptr) continue;

				Diligent::IShaderResourceVariable* var = pipe->GetStaticVariableByName(uni.type, uni.name.c_str());
				if (var == nullptr) RAWRBOX_CRITICAL("Failed to create pipeline '{}', could not find variable '{}' on '{}'", name, uni.name, magic_enum::enum_name(uni.type));

				var->Set(uni.uniform);
			}
		}

		// Bind ----
		if (!settings.bind.empty() && settings.signatures.empty()) {
			pipe->CreateShaderResourceBinding(&PipelineUtils::_binds[settings.bind], true);
		}
		//-----

		PipelineUtils::_pipelines[name] = std::move(pipe);
		return PipelineUtils::_pipelines[name];
	}

	Diligent::IShaderResourceBinding* PipelineUtils::getBind(const std::string& bindName) {
		const auto& fnd = PipelineUtils::_binds.find(bindName);
		if (fnd == PipelineUtils::_binds.end()) return nullptr;
		return fnd->second;
	}

	Diligent::ISampler* PipelineUtils::getSampler(uint32_t id) {
		const auto& fnd = PipelineUtils::_samplers.find(id);
		if (fnd == PipelineUtils::_samplers.end()) return nullptr;
		return fnd->second;
	}

	Diligent::IPipelineState* PipelineUtils::getPipeline(const std::string& pipe) {
		const auto& fnd = PipelineUtils::_pipelines.find(pipe);
		if (fnd == PipelineUtils::_pipelines.end()) return nullptr;
		return fnd->second;
	}

} // namespace rawrbox