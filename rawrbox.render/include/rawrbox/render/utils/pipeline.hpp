#pragma once

#include <rawrbox/utils/logger.hpp>

#include <RefCntAutoPtr.hpp>
#include <RenderStateCache.hpp>
#include <ShaderMacroHelper.hpp>

#include <DataBlob.h>
#include <PipelineState.h>
#include <PipelineStateCache.h>
#include <Shader.h>
#include <ShaderResourceVariable.h>

#include <filesystem>
#include <unordered_map>
#include <vector>

namespace rawrbox {
	struct PipeUniforms {
		Diligent::SHADER_TYPE type = Diligent::SHADER_TYPE_VERTEX;
		Diligent::IDeviceObject* uniform = nullptr;

		std::string name = "Constants";
	};

	struct PipePass {
		Diligent::IRenderPass* pass = nullptr;
		uint8_t index = 0;
	};

	struct PipeBlending {
		Diligent::BLEND_FACTOR src = Diligent::BLEND_FACTOR_ONE;
		Diligent::BLEND_FACTOR dest = Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
	};

	struct PipeSampler {
		Diligent::SHADER_TYPE type = Diligent::SHADER_TYPE_VERTEX;
		std::string name = "Constants";
	};

	struct PipeSettings {
		Diligent::PRIMITIVE_TOPOLOGY topology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		Diligent::CULL_MODE cull = Diligent::CULL_MODE_FRONT;
		Diligent::FILL_MODE fill = Diligent::FILL_MODE_SOLID;

		Diligent::COMPARISON_FUNCTION depth = Diligent::COMPARISON_FUNC_LESS;
		bool depthWrite = true;
		bool depthFormat = true;
		bool scissors = false;
		std::vector<rawrbox::PipeSampler> immutableSamplers = {};

		uint8_t renderTargets = 1;
		uint8_t viewports = 1;

		Diligent::TEXTURE_FORMAT renderTargetFormat = Diligent::TEX_FORMAT_UNKNOWN;
		Diligent::COLOR_MASK colorMask = Diligent::COLOR_MASK_ALL;
		std::vector<Diligent::COLOR_MASK> targetMasks = {}; // overrides colorMask

		rawrbox::PipePass renderPass = {};
		rawrbox::PipeBlending blending = {};

		Diligent::ShaderMacroHelper macros = {};
		std::vector<Diligent::IPipelineResourceSignature*> signatures = {};

		std::string pVS;
		std::string pPS;
		std::string pGS;

		std::string psEntry = "main";

		std::string bind;

		std::vector<rawrbox::PipeUniforms> uniforms = {};
		std::vector<Diligent::LayoutElement> layout = {};
		std::vector<Diligent::ShaderResourceVariableDesc> resources = {};

		Diligent::SHADER_RESOURCE_VARIABLE_TYPE resourceType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;
	};

	struct PipeComputeSettings {
		std::string pCS;
		std::string entry = "main";
		std::string bind;

		std::vector<rawrbox::PipeUniforms> uniforms = {};
		std::vector<Diligent::ShaderResourceVariableDesc> resources = {};
		std::vector<Diligent::IPipelineResourceSignature*> signatures = {};

		Diligent::SHADER_RESOURCE_VARIABLE_TYPE resourceType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;
		Diligent::ShaderMacroHelper macros = {};
	};

	class PipelineUtils {
	protected:
		static std::unordered_map<std::string, Diligent::RefCntAutoPtr<Diligent::IPipelineState>> _pipelines;
		static std::unordered_map<std::string, Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding>> _binds;
		static std::unordered_map<std::string, Diligent::RefCntAutoPtr<Diligent::IShader>> _shaders;
		static std::unordered_map<uint32_t, Diligent::RefCntAutoPtr<Diligent::ISampler>> _samplers;
		static std::unordered_map<Diligent::SHADER_TYPE, Diligent::ShaderMacroHelper> _globalMacros;

		// Pipelines compiling in the background ---
		static std::vector<std::pair<Diligent::IPipelineState*, std::string>> _compiling; // Desc is not readable until compiled
		static size_t _compilingTotal;
		// ------

		static Diligent::RefCntAutoPtr<Diligent::IRenderStateCache> _stateCache;
		static Diligent::RefCntAutoPtr<Diligent::IPipelineStateCache> _psoCache;

		static std::filesystem::path _stateCachePath;
		static std::filesystem::path _psoCachePath;

		static std::unique_ptr<rawrbox::Logger> _logger;

		[[nodiscard]] static Diligent::RefCntAutoPtr<Diligent::IDataBlob> loadCache(const std::filesystem::path& path);
		static void saveCache(const std::filesystem::path& path, const Diligent::IDataBlob& data);

	public:
		static Diligent::ISampler* defaultSampler;
		static bool initialized;

		// ---
		static void init(Diligent::IRenderDevice& device);
		static void shutdown();

		// ASYNC COMPILE ---
		[[nodiscard]] static bool isCompiling();             // Drops finished pipelines, true while any is still compiling
		[[nodiscard]] static float getCompileProgress();     // 0 - 1 over the current batch
		[[nodiscard]] static std::string getCompilingName(); // Oldest pipeline still compiling
		static void waitCompiling();
		// ------

		static Diligent::ISampler* registerSampler(uint32_t id, Diligent::SamplerDesc desc);
		static Diligent::IShader* compileShader(const std::string& name, Diligent::SHADER_TYPE type, const Diligent::ShaderMacroHelper& macros = {}, const std::string& entry = "main");
		static std::vector<Diligent::ImmutableSamplerDesc> compileSamplers(const std::vector<rawrbox::PipeSampler>& samplers);

		static Diligent::IPipelineState* createComputePipeline(const std::string& name, rawrbox::PipeComputeSettings settings);
		static Diligent::IPipelineState* createPipeline(const std::string& name, rawrbox::PipeSettings settings);

		template <typename T = std::string>
		static void registerGlobalMacro(const Diligent::SHADER_TYPE type, const std::string& macro, const T& val) {
			PipelineUtils::_globalMacros[type].Add(macro.c_str(), val);
		}

		[[nodiscard]] static Diligent::ISampler* getSampler(uint32_t id);
		[[nodiscard]] static Diligent::IShaderResourceBinding* getBind(const std::string& bindName);
		[[nodiscard]] static Diligent::IPipelineState* getPipeline(const std::string& pipe);
	};
} // namespace rawrbox