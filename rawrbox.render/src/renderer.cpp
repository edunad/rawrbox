
#ifndef ENGINE_DLL
	#define ENGINE_DLL 1
#endif

#if RAWRBOX_SUPPORT_DX11
	#include <EngineFactoryD3D11.h>
#endif

#if RAWRBOX_SUPPORT_DX12
// clang-format off
	#include <d3d12.h>

	#include <EngineFactoryD3D12.h>
	#include <RenderDeviceD3D12.h>
// clang-format on
#endif

#if RAWRBOX_SUPPORT_GL
	#include <EngineFactoryOpenGL.h>
#endif

#if RAWRBOX_SUPPORT_VULKAN
// clang-format off
	#include <vulkan/vulkan.h>

	#include <EngineFactoryVk.h>
	#include <RenderDeviceVk.h>
// clang-format on
#endif

#if RAWRBOX_SUPPORT_METAL
	#include <EngineFactoryMtl.h>
#endif

#include <rawrbox/render/bindless.hpp>
#include <rawrbox/render/renderer.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/render/text/engine.hpp>
#include <rawrbox/render/textures/utils/utils.hpp>
#include <rawrbox/render/textures/webp.hpp>
#include <rawrbox/render/utils/debug_draw.hpp>
#include <rawrbox/render/utils/instance.hpp>
#include <rawrbox/render/utils/loading.hpp>
#include <rawrbox/render/utils/render.hpp>
#include <rawrbox/render/utils/swapchain.hpp>
#include <rawrbox/render/utils/uniform_cache.hpp>
#include <rawrbox/utils/threading.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <DXCompiler.hpp>

#include <ShaderSourceFactoryUtils.h>

#include <ranges>
#include <thread>
#include <utility>

namespace rawrbox {
	RendererBase::RendererBase(Diligent::RENDER_DEVICE_TYPE type, Diligent::NativeWindow window, const rawrbox::Vector2u& size, const rawrbox::Vector2u& monitorSize, const rawrbox::Colorf& clearColor) : _clearColor(clearColor), _size(size), _monitorSize(monitorSize), _window(window), _type(type) {
		const uint32_t hardware = std::thread::hardware_concurrency();
		this->_renderThreads = std::min<uint32_t>(RB_RENDER_MAX_THREADS, hardware > 1U ? hardware - 1U : 0U);
	}
	RendererBase::~RendererBase() {
		this->_threadPool.reset();
		rawrbox::LoadingUtils::clear();

		this->_stencil.reset();
		this->_occlusion.reset();
		this->_logger.reset();
		this->_GPUBlit.reset();
#ifdef TRACY_ENABLE
		this->_profiler.reset();
#endif

		this->_renderPlugins.clear();
		this->_cameras.clear();

		RAWRBOX_DESTROY(this->_device);
		RAWRBOX_DESTROY(this->_context);
		RAWRBOX_DESTROY(this->_swapChain);
	}

#ifdef _DEBUG
	constexpr uint32_t ASYNC_COMPILE_THREADS = 2U; // On debug, Vulkan locks the threads to 1
#else
	constexpr uint32_t ASYNC_COMPILE_THREADS = 0xFFFFFFFFU; // Diligent picks
#endif

	void RendererBase::init(Diligent::DeviceFeatures features) {
		Diligent::SwapChainDesc SCDesc;
		SCDesc.ColorBufferFormat = Diligent::TEX_FORMAT_RGBA8_UNORM; // Don't use SRGB

		// Enable required features --------------------------
		features.WireframeFill = Diligent::DEVICE_FEATURE_STATE_ENABLED;
		features.SparseResources = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;

		features.GeometryShaders = Diligent::DEVICE_FEATURE_STATE_ENABLED;
		features.ComputeShaders = Diligent::DEVICE_FEATURE_STATE_ENABLED;
		// features.Tessellation = Diligent::DEVICE_FEATURE_STATE_ENABLED;

		features.BindlessResources = Diligent::DEVICE_FEATURE_STATE_ENABLED;
		features.ShaderResourceRuntimeArrays = Diligent::DEVICE_FEATURE_STATE_ENABLED;

		features.VertexPipelineUAVWritesAndAtomics = Diligent::DEVICE_FEATURE_STATE_ENABLED;
		features.PixelUAVWritesAndAtomics = Diligent::DEVICE_FEATURE_STATE_ENABLED;

		features.AsyncShaderCompilation = Diligent::DEVICE_FEATURE_STATE_ENABLED;
		features.IndependentBlend = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
		// ---------------------------------------------------

#ifdef _DEBUG
		features.PipelineStatisticsQueries = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
		features.DurationQueries = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
#endif

#ifdef TRACY_ENABLE
		features.TimestampQueries = Diligent::DEVICE_FEATURE_STATE_ENABLED;
#endif
		// --------------

		// PLUGIN REQUIREMENTS ---
		for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
			if (plugin.second == nullptr) continue;
			plugin.second->requirements(features);
		}
		// -----------------------

		// Initialize engine -----
		if (this->_transparent && this->_type != Diligent::RENDER_DEVICE_TYPE_D3D12 && this->_type != Diligent::RENDER_DEVICE_TYPE_VULKAN)
			this->_logger->warn("Transparent window buffer is only supported on D3D12 & Vulkan");

		switch (this->_type) {
#if RAWRBOX_SUPPORT_DX12
			case Diligent::RENDER_DEVICE_TYPE_D3D12:
				{
	#if ENGINE_DLL
					// Load the dll and import GetEngineFactoryD3D12() function
					Diligent::GetEngineFactoryD3D12Type GetEngineFactoryD3D12 = Diligent::LoadGraphicsEngineD3D12();
	#endif
					Diligent::IEngineFactoryD3D12* pFactoryD3D12 = GetEngineFactoryD3D12();
					this->_engineFactory = pFactoryD3D12;

					Diligent::EngineD3D12CreateInfo EngineCI;
					EngineCI.Features = features;
					EngineCI.NumAsyncShaderCompilationThreads = ASYNC_COMPILE_THREADS;
					EngineCI.NumDeferredContexts = this->_renderThreads;
	#ifdef TRACY_ENABLE
					EngineCI.QueryPoolSizes[Diligent::QUERY_TYPE_TIMESTAMP] += RB_RENDER_PROFILER_FRAMES * RB_RENDER_PROFILER_QUERIES;
	#endif
					// EngineCI.D3D12ValidationFlags = Diligent::D3D12_VALIDATION_FLAG_NONE;
					// EngineCI.EnableValidation = false;

					if (this->overrideHEAP != nullptr) {
						std::pair<uint32_t, uint32_t> heap = this->overrideHEAP();

						EngineCI.GPUDescriptorHeapDynamicSize[0] = heap.first;
						EngineCI.GPUDescriptorHeapSize[0] = heap.second;
					} else {
						EngineCI.GPUDescriptorHeapDynamicSize[0] = 32768;
						EngineCI.GPUDescriptorHeapSize[1] = 128;
						EngineCI.GPUDescriptorHeapDynamicSize[1] = 2048 - 128;
						EngineCI.DynamicDescriptorAllocationChunkSize[0] = 32;
						EngineCI.DynamicDescriptorAllocationChunkSize[1] = 8;
					}

					std::vector<Diligent::IDeviceContext*> contexts(1U + EngineCI.NumDeferredContexts, nullptr);
					pFactoryD3D12->CreateDeviceAndContextsD3D12(EngineCI, &this->_device, contexts.data());
					this->addDeferredContexts(contexts);

					// Shader compiler ---
					Diligent::RefCntAutoPtr<Diligent::IRenderDeviceD3D12> deviceD3D12(this->_device, Diligent::IID_RenderDeviceD3D12);
					Diligent::IDXCompiler* dxc = deviceD3D12->GetDXCompiler();

					if (dxc == nullptr || !dxc->IsLoaded()) {
						this->_logger->warn("DXC failed to load, shaders will fail to compile!");
					} else {
						this->_logger->info("Using {} for shader compilation", fmt::styled(fmt::format("DXC v{}.{}", dxc->GetVersion().Major, dxc->GetVersion().Minor), fmt::fg(fmt::color::coral)));
					}
					// ----

					if (this->_transparent) {
						rawrbox::SwapChainUtils::create(this->_device, this->_context, SCDesc, this->_window, &this->_swapChain);
					} else {
						pFactoryD3D12->CreateSwapChainD3D12(this->_device, this->_context, SCDesc, Diligent::FullScreenModeDesc(false), this->_window, &this->_swapChain);
					}
				}
				break;
#endif // D3D12_SUPPORTED

#if RAWRBOX_SUPPORT_VULKAN
			case Diligent::RENDER_DEVICE_TYPE_VULKAN:
				{
	#if EXPLICITLY_LOAD_ENGINE_VK_DLL
					// Load the dll and import GetEngineFactoryVk() function
					Diligent::GetEngineFactoryVkType GetEngineFactoryVk = Diligent::LoadGraphicsEngineVk();
					Diligent::IEngineFactoryVk* pFactoryVk = GetEngineFactoryVk();
	#else
					Diligent::IEngineFactoryVk* pFactoryVk = Diligent::LoadAndGetEngineFactoryVk();
	#endif
					this->_engineFactory = pFactoryVk;

					Diligent::EngineVkCreateInfo EngineCI;
					EngineCI.Features = features;
					EngineCI.NumAsyncShaderCompilationThreads = ASYNC_COMPILE_THREADS;
					EngineCI.NumDeferredContexts = this->_renderThreads;
					EngineCI.MainDescriptorPoolSize.NumSampledImageDescriptors += RB_RENDER_MAX_TEXTURES + RB_RENDER_MAX_VERTEX_TEXTURES;
	#ifdef TRACY_ENABLE
					EngineCI.QueryPoolSizes[Diligent::QUERY_TYPE_TIMESTAMP] += RB_RENDER_PROFILER_FRAMES * RB_RENDER_PROFILER_QUERIES;
	#endif
	#ifdef _WIN32
					EngineCI.pDxCompilerPath = "dxcompiler.dll";
	#else
					EngineCI.pDxCompilerPath = "./libdxcompiler.so";
	#endif

					if (this->overrideHEAP != nullptr) {
						std::pair<uint32_t, uint32_t> heap = this->overrideHEAP();

						EngineCI.DynamicHeapSize = heap.first;
						EngineCI.DynamicHeapPageSize = heap.second;
					} else {
						EngineCI.DynamicHeapSize = 128 << 20;
						EngineCI.DynamicHeapPageSize = 2 << 20;
					}

					std::vector<Diligent::IDeviceContext*> contexts(1U + EngineCI.NumDeferredContexts, nullptr);
					pFactoryVk->CreateDeviceAndContextsVk(EngineCI, &this->_device, contexts.data());
					this->addDeferredContexts(contexts);

					// Shader compiler ---
					Diligent::RefCntAutoPtr<Diligent::IRenderDeviceVk> deviceVk(this->_device, Diligent::IID_RenderDeviceVk);
					Diligent::IDXCompiler* dxc = deviceVk->GetDXCompiler();

					if (dxc == nullptr || !dxc->IsLoaded()) {
						this->_logger->warn("DXC failed to load! Using glslang");
					} else {
						this->_logger->info("Using {} for shader compilation", fmt::styled(fmt::format("DXC v{}.{}", dxc->GetVersion().Major, dxc->GetVersion().Minor), fmt::fg(fmt::color::coral)));
					}
					// ----

	#ifdef _WIN32
					if (this->_transparent && !rawrbox::SwapChainUtils::createVk(this->_device, this->_context, SCDesc, this->_window, this->_vsync, &this->_swapChain)) {
						this->_logger->warn("Vulkan driver does not support transparent windows!");
					}
	#endif

					if (this->_swapChain == nullptr) pFactoryVk->CreateSwapChainVk(this->_device, this->_context, SCDesc, this->_window, &this->_swapChain);
				}
				break;
#endif // VULKAN_SUPPORTED

#if RAWRBOX_SUPPORT_DX11
			case Diligent::RENDER_DEVICE_TYPE_D3D11:
				{
	#if ENGINE_DLL
					Diligent::GetEngineFactoryD3D11Type GetEngineFactoryD3D11 = Diligent::LoadGraphicsEngineD3D11(); // Load the dll and import GetEngineFactoryD3D11() function
	#endif
					Diligent::IEngineFactoryD3D11* pFactoryD3D11 = GetEngineFactoryD3D11();
					this->_engineFactory = pFactoryD3D11;

					Diligent::EngineD3D11CreateInfo EngineCI;
					EngineCI.Features = features;
					EngineCI.NumDeferredContexts = this->_renderThreads;

					std::vector<Diligent::IDeviceContext*> contexts(1U + EngineCI.NumDeferredContexts, nullptr);
					pFactoryD3D11->CreateDeviceAndContextsD3D11(EngineCI, &this->_device, contexts.data());
					this->addDeferredContexts(contexts);
					pFactoryD3D11->CreateSwapChainD3D11(this->_device, this->_context, SCDesc, Diligent::FullScreenModeDesc{}, this->_window, &this->_swapChain);
				}
				break;
#endif

#if RAWRBOX_SUPPORT_GL
			case Diligent::RENDER_DEVICE_TYPE_GL:
				{
	#if EXPLICITLY_LOAD_ENGINE_GL_DLL
					// Load the dll and import GetEngineFactoryOpenGL() function
					Diligent::GetEngineFactoryOpenGLType GetEngineFactoryOpenGL = Diligent::LoadGraphicsEngineOpenGL();
					Diligent::IEngineFactoryOpenGL* pFactoryOpenGL = GetEngineFactoryOpenGL();
	#else
					Diligent::IEngineFactoryOpenGL* pFactoryOpenGL = Diligent::GetEngineFactoryOpenGL();
	#endif
					this->_engineFactory = pFactoryOpenGL;

					Diligent::EngineGLCreateInfo EngineCI;
					EngineCI.Features = features;
					EngineCI.Window = this->_window;

					if (this->_renderThreads != 0) {
						this->_logger->warn("OpenGL does not support deferred contexts, disabling render threads");
						this->_renderThreads = 0;
					}

					pFactoryOpenGL->CreateDeviceAndSwapChainGL(EngineCI, &this->_device, &this->_context, SCDesc, &this->_swapChain);
				}
				break;
#endif // GL_SUPPORTED

			default: RAWRBOX_CRITICAL("Invalid diligent api");
		}

		// Check device limitations ---
		if (!(this->_device->GetAdapterInfo().DrawCommand.CapFlags & Diligent::DRAW_COMMAND_CAP_FLAG_BASE_VERTEX)) {
			RAWRBOX_CRITICAL("Base vertex not supported");
		}
		// ----------------------------

		if (this->_threadPool == nullptr)
			this->_threadPool = std::make_unique<rawrbox::RenderThreadPool>(*this->_context, std::vector<Diligent::RefCntAutoPtr<Diligent::IDeviceContext>>{});

#ifdef TRACY_ENABLE
		this->_profiler = std::make_unique<rawrbox::GPUProfiler>(*this->_device, *this->_context);
#endif

		// Setup shader pipeline if not exists
		if (rawrbox::SHADER_FACTORY == nullptr) {
			std::filesystem::path rootDir = this->getShadersDirectory();
			if (!rawrbox::VFS::contains(rootDir)) RAWRBOX_CRITICAL("Shaders directory '{}' not found!", rootDir.generic_string());

			std::vector<std::string> names = {};
			std::vector<std::string> sources = {};

			for (const std::filesystem::path& file : rawrbox::VFS::list(rootDir, true)) {
				const std::vector<uint8_t> data = rawrbox::VFS::read(file);

				names.push_back(rawrbox::VFS::normalize(file.lexically_relative(rootDir)));
				sources.emplace_back(data.begin(), data.end());
			}

			std::vector<Diligent::MemoryShaderSourceFileInfo> files = {};
			for (size_t i = 0; i < names.size(); i++) {
				files.emplace_back(names[i].c_str(), sources[i].c_str(), static_cast<Diligent::Uint32>(sources[i].size()));
			}

			this->_logger->debug("Initializing shader factory (using {}, {} files)", fmt::styled(rootDir.generic_string(), fmt::fg(fmt::color::coral)), sources.size());
			Diligent::CreateMemoryShaderSourceFactory({files.data(), static_cast<Diligent::Uint32>(files.size()), true}, &rawrbox::SHADER_FACTORY);
		}
		// -----------

		if (this->_engineFactory == nullptr) RAWRBOX_CRITICAL("Failed to initialize");

		// Single draw call to setup window background
		this->clear();
		this->frame();
		// --------------

		// Init pipelines ---
		rawrbox::PipelineUtils::init(*this->device());
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_VERTEX, "MAX_BONES_PER_MODEL", RB_RENDER_MAX_BONES_PER_MODEL);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_VERTEX, "MAX_BONES_PER_VERTEX", RB_MAX_BONES_PER_VERTEX);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_PIXEL, "MAX_POST_DATA", RB_RENDER_MAX_POST_DATA);

#ifdef _DEBUG
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_VERTEX, "_DEBUG", true);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_PIXEL, "_DEBUG", true);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_GEOMETRY, "_DEBUG", true);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_COMPUTE, "_DEBUG", true);
#endif

		// THESE ARE ALWAYS REGISTERED TO THOSE INDEXES, IF THAT CHANGES, THEN SOMETHING WENT REAALLYYY WRONG
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_PIXEL, "MISSING_TEXTURE_ID", 0);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_VERTEX, "MISSING_TEXTURE_ID", 0);

		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_PIXEL, "WHITE_TEXTURE_ID", 1);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_VERTEX, "WHITE_TEXTURE_ID", 1);

		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_PIXEL, "BLACK_TEXTURE_ID", 2);
		rawrbox::PipelineUtils::registerGlobalMacro(Diligent::SHADER_TYPE_VERTEX, "BLACK_TEXTURE_ID", 2);
		// --------------
		// ----------------------

		// Init plugins ---
		for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
			if (plugin.second == nullptr) continue;
			this->_logger->info("Initializing '{}' renderer plugin", fmt::styled(plugin.first, fmt::fg(fmt::color::coral)));
			plugin.second->initialize(this->getSize());
		}
		// -----------------------

		// Init bindless ---
		rawrbox::BindlessManager::init();
		// -----------------

		// Init default textures ---
		this->_logger->info("Initializing default textures");

		if (rawrbox::MISSING_TEXTURE == nullptr) {
			rawrbox::MISSING_TEXTURE = std::make_shared<rawrbox::TextureMissing>();
			rawrbox::MISSING_TEXTURE->upload(); // 0
		}

		if (rawrbox::MISSING_VERTEX_TEXTURE == nullptr) {
			rawrbox::MISSING_VERTEX_TEXTURE = std::make_shared<rawrbox::TextureMissing>();
			rawrbox::MISSING_VERTEX_TEXTURE->setType(rawrbox::TEXTURE_TYPE::VERTEX);
			rawrbox::MISSING_VERTEX_TEXTURE->upload(); // 0
		}

		if (rawrbox::WHITE_TEXTURE == nullptr) {
			rawrbox::WHITE_TEXTURE = std::make_shared<rawrbox::TextureFlat>(rawrbox::Vector2u(2U, 2U), rawrbox::Colors::White());
			rawrbox::WHITE_TEXTURE->upload(); // 1
		}

		if (rawrbox::BLACK_TEXTURE == nullptr) {
			rawrbox::BLACK_TEXTURE = std::make_shared<rawrbox::TextureFlat>(rawrbox::Vector2u(2U, 2U), rawrbox::Colors::Black());
			rawrbox::BLACK_TEXTURE->upload(); // 2
		}

		if (rawrbox::NORMAL_TEXTURE == nullptr) {
			rawrbox::NORMAL_TEXTURE = std::make_shared<rawrbox::TextureFlat>(rawrbox::Vector2u(2U, 2U), rawrbox::Color::RGBHex(0x7f7fff));
			rawrbox::NORMAL_TEXTURE->upload(); // 3
		}

		if (rawrbox::CHECKER_TEXTURE == nullptr) {
			std::vector<uint8_t> checker = rawrbox::TextureUtils::generateCheckboard({256U, 256U}, rawrbox::Color::RGBHex(0x161618), rawrbox::Color::RGBHex(0x2a2a2d), 8U);

			rawrbox::CHECKER_TEXTURE = std::make_shared<rawrbox::TextureImage>(rawrbox::Vector2u(256U, 256U), checker, uint8_t(4));
			rawrbox::CHECKER_TEXTURE->setName("CHECKER_TEXTURE");
			rawrbox::CHECKER_TEXTURE->upload(); // 4
		}

		// -------------------------

		// Init cameras ---
		this->setActiveCamera(this->_cameras.front().get());
		for (std::unique_ptr<rawrbox::CameraBase>& camera : this->_cameras) {
			camera->initialize();
		}

		rawrbox::MAIN_CAMERA->upload();
		// -----------------

		// Bind signatures ---
		rawrbox::BindlessManager::bindSignatures();
		// -------

		// Init default fonts ------
		this->_logger->info("Loading default fonts");

		if (rawrbox::DEBUG_FONT_REGULAR == nullptr) {
			rawrbox::DEBUG_FONT_REGULAR = rawrbox::TextEngine::load("./assets/fonts/SourceCodePro-Regular.ttf", 11U);
		}

		if (rawrbox::DEBUG_FONT_BOLD == nullptr) {
			rawrbox::DEBUG_FONT_BOLD = rawrbox::TextEngine::load("./assets/fonts/SourceCodePro-Bold.ttf", 11U);
		}

		if (rawrbox::DEBUG_FONT_ITALIC == nullptr) {
			rawrbox::DEBUG_FONT_ITALIC = rawrbox::TextEngine::load("./assets/fonts/SourceCodePro-Italic.ttf", 11U);
		}
		// ------

		// Init render utils ---
		rawrbox::RenderUtils::init();
		rawrbox::DebugDraw::init();
		rawrbox::InstanceUtils::init();
		// -------------------------

		// Setup stencil, ready before anything else so it can draw the compile progress ---
		this->_stencil = std::make_unique<rawrbox::Stencil>(this->_size);
		this->_stencil->upload();

		rawrbox::PipelineUtils::waitCompiling();
		// ------------------

		// Upload plugins ---
		for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
			if (plugin.second == nullptr) continue;
			this->_logger->info("Uploading '{}' renderer plugin", fmt::styled(plugin.first, fmt::fg(fmt::color::coral)));
			plugin.second->upload();
		}
		// -----------------------

		// Setup blit ----
		this->_GPUBlit = std::make_unique<rawrbox::TextureBLIT>(rawrbox::Vector2u{RB_RENDER_GPU_PICK_SAMPLE_SIZE, RB_RENDER_GPU_PICK_SAMPLE_SIZE});
		this->_GPUBlit->upload();
		// ---------------

		// Setup occlusion ----
		this->_occlusion = std::make_unique<rawrbox::Occlusion>();
		this->_occlusion->upload(*rawrbox::MAIN_CAMERA);
		// ------------------

		// Precompile materials ---
		for (const std::function<void()>& build : this->_precompile) {
			build();
		}

		this->_precompile.clear();
		// ------------------

		this->playIntro();
		this->_initialized = true;
	}

	void RendererBase::resize(const rawrbox::Vector2u& size, const rawrbox::Vector2u& monitorSize) {
		if (this->_swapChain == nullptr) return;
		this->_swapChain->Resize(size.x, size.y);

		// Resize plugins --
		for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
			if (plugin.second == nullptr) continue;
			plugin.second->resize(size);
		}
		// --------------------

		if (this->_stencil != nullptr) this->_stencil->resize(size);

		this->_size = size;
		this->_monitorSize = monitorSize;
	}

	// PLUGINS ---------------------------
	bool RendererBase::hasPlugin(const std::string& plugin) const {
		return std::ranges::any_of(this->_renderPlugins, [&plugin](const auto& entry) {
			return entry.first == plugin;
		});
	}

	const rawrbox::RenderPluginList& RendererBase::getPlugins() const { return this->_renderPlugins; }
	// -----------------------------------

	void RendererBase::setDrawCall(std::function<void(const rawrbox::CameraBase&, const rawrbox::DrawPass&)> call) { this->_drawCall = std::move(call); }

	void RendererBase::update() {
		ZoneScopedN("RendererBase::update");
		if (this->_currentIntro != nullptr) {
			if (this->_introComplete) {
				this->_introList.erase(this->_introList.begin());

				// Done?
				if (this->_introList.empty()) {
					this->setDrawCall(this->_tempRender);
					this->introComplete();
				} else {
					this->_currentIntro = &this->_introList.begin()->second;
					this->_introComplete = false;
				}

				return;
			}
		} else {
			// Update cameras ---
			for (std::unique_ptr<rawrbox::CameraBase>& camera : this->_cameras) {
				if (!camera->isEnabled()) continue;
				camera->update();
			}
			// -----------------------

			// Update plugins --
			for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
				if (plugin.second == nullptr || !plugin.second->isEnabled()) continue;
				ZoneTransientN(zone, plugin.first.c_str(), true);
				plugin.second->update();
			}
			// --------------------
		}
	}

	void RendererBase::render() {
		if (this->_swapChain == nullptr || this->_context == nullptr || this->_device == nullptr) RAWRBOX_CRITICAL("Failed to bind swapChain / context / device! Did you call 'init' ?");
		if (this->_drawCall == nullptr) RAWRBOX_CRITICAL("Missing draw call! Did you call 'setDrawCall' ?");
		if (rawrbox::MAIN_CAMERA == nullptr || this->_cameras.empty()) RAWRBOX_CRITICAL("Missing cameras! Did you call 'createCamera' ?");

#ifdef TRACY_ENABLE
		this->_profiler->collect();
#endif

		// Clear backbuffer ----
		this->clear();
		// ---------------------

		// Update textures ---
		rawrbox::BindlessManager::update();
		// --------------------

		// Pipelines still compiling, show intros only ---
		if (rawrbox::PipelineUtils::isCompiling()) {
			rawrbox::MAIN_CAMERA->updateStatic();
			rawrbox::MAIN_CAMERA->updateBuffer();
			this->_context->CommitShaderResources(rawrbox::BindlessManager::signatureBind, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);

			if (this->_currentIntro != nullptr) this->_drawCall(*rawrbox::MAIN_CAMERA, rawrbox::DrawPass::PASS_OVERLAY);

			rawrbox::LoadingUtils::draw(*this->_stencil, this->_size.cast<float>());
			this->_stencil->render();

			this->frame();
			return;
		}
		// --------------------

		for (std::unique_ptr<rawrbox::CameraBase>& camera : this->_cameras) {
			if (!camera->isEnabled()) continue;
			RAWRBOX_RENDER_ZONE("Camera");
			this->_passCamera = camera.get();

			// Update camera buffers --
			camera->updateStatic();
			camera->updateBuffer();
			// -----------

			// Perform pre-render --
			for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
				if (plugin.second == nullptr || !plugin.second->isEnabled()) continue;
				RAWRBOX_RENDER_ZONE(fmt::format("{}::preRender", plugin.first));
				plugin.second->preRender(*camera);
			}
			// -----------------------

			// Commit graphics signature --
			this->_context->CommitShaderResources(rawrbox::BindlessManager::signatureBind, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
			// -----------------------

			// Perform world --
			const bool occlusion = camera.get() == rawrbox::MAIN_CAMERA;
			if (occlusion) this->_occlusion->begin();

			{
				RAWRBOX_RENDER_ZONE("World");
				camera->begin();
				this->_drawCall(*camera, rawrbox::DrawPass::PASS_WORLD);
				camera->end();
			}

			if (occlusion) this->_occlusion->end(*camera);
			//  -----------------

			// Perform post-render --
			for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
				if (plugin.second == nullptr || !plugin.second->isEnabled()) continue;
				RAWRBOX_RENDER_ZONE(fmt::format("{}::postRender", plugin.first));
				plugin.second->postRender(*camera);
			}
			// -----------------------
		}

		this->_passCamera = nullptr;
		RAWRBOX_RENDER_PLOT("Draw calls: World");

		// Render main camera ----
		const rawrbox::AABBf present = rawrbox::MAIN_CAMERA->getPresentRect();
		Diligent::Viewport viewport = {present.pos.x, present.pos.y, present.size.x, present.size.y};

		this->_context->SetViewports(1, &viewport, this->_size.x, this->_size.y);
		rawrbox::RenderUtils::renderQUAD(*rawrbox::MAIN_CAMERA->getRenderTarget());
		this->_context->SetViewports(1, nullptr, 0, 0);
		// ------------------

		// Perform overlay, only MAIN camera does it --
		{
			RAWRBOX_RENDER_ZONE("Overlay");
			this->_drawCall(*rawrbox::MAIN_CAMERA, rawrbox::DrawPass::PASS_OVERLAY);
		}

		RAWRBOX_RENDER_PLOT("Draw calls: Overlay");
		// ---------------------------------------------

		// Perform stencil --
		if (this->_stencil != nullptr) {
			RAWRBOX_RENDER_ZONE("Stencil");
			if (rawrbox::LoadingUtils::hasTasks()) rawrbox::LoadingUtils::draw(*this->_stencil, this->_size.cast<float>());
			this->_stencil->render();
		}

		RAWRBOX_RENDER_PLOT("Draw calls: Stencil");
		// ---------------------------------------------

		// Submit ---
		this->frame();
		// ---------------------
	}

	void RendererBase::clear() {
		if (this->_swapChain == nullptr || this->_context == nullptr) return;

		Diligent::ITextureView* pRTV = this->_swapChain->GetCurrentBackBufferRTV();
		Diligent::ITextureView* pDSV = this->_swapChain->GetDepthBufferDSV();

		// Reset render target
		this->_context->SetRenderTargets(1, &pRTV, pDSV, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

		// Clear the back buffer
		if (!this->_introComplete) {
			std::array<float, 4> clear = {0, 0, 0, 1};
			this->_context->ClearRenderTarget(pRTV, clear.data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
		} else {
			this->_context->ClearRenderTarget(pRTV, this->_clearColor.data().data(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
		}

		this->_context->ClearDepthStencil(pDSV, Diligent::CLEAR_DEPTH_FLAG, 1.F, 0, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
	}

	void RendererBase::frame() {
		ZoneScopedN("RendererBase::frame");
		this->_swapChain->Present(this->_vsync ? 1 : 0); // Submit
		if (this->_threadPool != nullptr) this->_threadPool->finishFrame();

		rawrbox::FRAME = this->_context->GetFrameNumber();
	}

	void RendererBase::addDeferredContexts(std::vector<Diligent::IDeviceContext*>& contexts) {
		if (contexts.empty() || contexts.front() == nullptr) RAWRBOX_CRITICAL("Failed to create the immediate context");
		this->_context.Attach(contexts.front());

		std::vector<Diligent::RefCntAutoPtr<Diligent::IDeviceContext>> deferred = {};
		deferred.reserve(contexts.size() - 1);

		for (size_t i = 1; i < contexts.size(); i++) {
			if (contexts[i] == nullptr) RAWRBOX_CRITICAL("Failed to create deferred context #{}", i - 1);
			deferred.emplace_back().Attach(contexts[i]);
		}

		contexts.clear();
		this->_threadPool = std::make_unique<rawrbox::RenderThreadPool>(*this->_context, std::move(deferred));
	}

	void RendererBase::setRenderThreads(uint32_t threads) {
		if (this->_initialized || this->_device != nullptr) RAWRBOX_CRITICAL("'setRenderThreads' must be called before 'init'!");

		const uint32_t hardware = std::thread::hardware_concurrency();
		const uint32_t max = std::min<uint32_t>(RB_RENDER_MAX_THREADS, hardware > 1U ? hardware - 1U : 0U);

		if (threads > max) this->_logger->warn("Requested {} render threads, clamping to {}", threads, max);
		this->_renderThreads = std::min(threads, max);
	}

	uint32_t RendererBase::getRenderThreads() const { return this->_renderThreads; }

	void RendererBase::parallelRender(uint32_t count, const rawrbox::RenderThreadPool::RecordFunc& record, std::span<const uint32_t> weights, uint32_t grain) {
		if (this->_threadPool == nullptr) RAWRBOX_CRITICAL("Renderer not initialized! Did you call 'init' ?");

		rawrbox::TextureRender* target = this->_passCamera != nullptr ? this->_passCamera->getRenderTarget() : nullptr;
		if (target == nullptr || !target->isRecording()) RAWRBOX_CRITICAL("'parallelRender' can only be called during 'PASS_WORLD'");

		const rawrbox::RenderThreadPool::SetupFunc setup = [this, target](Diligent::IDeviceContext& context) {
			target->bindContext(context);
			rawrbox::BindlessManager::bindContext(context);

			for (std::unique_ptr<rawrbox::RenderPlugin>& val : this->_renderPlugins | std::views::values) {
				if (val == nullptr || !val->isEnabled()) continue;
				val->bindContext(context);
			}
		};

		this->_occlusion->prepareParallel(*this->_context);
		if (!this->_threadPool->record(count, record, setup, weights, grain)) return;

		target->bindContext(*this->_context);
		this->_context->CommitShaderResources(rawrbox::BindlessManager::signatureBind, Diligent::RESOURCE_STATE_TRANSITION_MODE_NONE);
		rawrbox::UniformCache::reset();
	}

	rawrbox::RenderThreadPool* RendererBase::threadPool() const { return this->_threadPool.get(); }

	// INTRO ------
	void RendererBase::playIntro() {
		if (this->_skipIntros) {
			this->introComplete();
			return;
		}

		// Temp store renders for overriding ---
		this->_tempRender = this->_drawCall;
		// -------------

		this->_drawCall = [this](const rawrbox::CameraBase& /*camera*/, const rawrbox::DrawPass& pass) {
			if (pass != rawrbox::DrawPass::PASS_OVERLAY) return;
			rawrbox::Vector2f screenSize = this->_size.cast<float>();

			if (this->_currentIntro != nullptr && this->_currentIntro->isValid() && this->_currentIntro->texture->isValid()) {
				this->_stencil->drawBox({}, screenSize, this->_currentIntro->background); // Background

				if (this->_currentIntro->cover) {
					this->_stencil->drawTexture({0, 0}, {screenSize.x, screenSize.y}, *this->_currentIntro->texture);
				} else {
					rawrbox::Vector2f size = this->_currentIntro->texture->getSize().cast<float>();
					this->_stencil->drawTexture({screenSize.x / 2.F - size.x / 2.F, screenSize.y / 2.F - size.y / 2.F}, {size.x, size.y}, *this->_currentIntro->texture);
				}

			} else {
				this->_stencil->drawBox({}, screenSize, rawrbox::Colors::Black()); // Background
			}

			this->_stencil->render();
		};

		// Load webp intros -----------------------
		rawrbox::ASYNC::run([this]() {
			// Load ----
			for (std::pair<const std::string, rawrbox::RawrboxIntro>& intro : this->_introList) {
				intro.second.texture = std::make_shared<rawrbox::TextureWEBP>(intro.first);
				intro.second.texture->setLoop(false);
				intro.second.texture->setSpeed(intro.second.speed);
				intro.second.texture->onEnd += [this]() {
					this->_introComplete = true;
				};

				intro.second.texture->upload();
			}

			// First intro on the list
			this->_currentIntro = &this->_introList.begin()->second;
		});
		// -------------------------
	}

	void RendererBase::introComplete() {
		this->_introList.clear();
		this->_currentIntro = nullptr;
		this->_introComplete = true;

		if (this->onIntroCompleted != nullptr) this->onIntroCompleted();
	}

	void RendererBase::skipIntros(bool skip) {
		if (skip) this->_logger->debug("Skipping intros :(");
		this->_skipIntros = skip;
	}

	void RendererBase::addIntro(const std::filesystem::path& webpPath, float speed, bool cover, const rawrbox::Colorf& color) {
		if (webpPath.extension() != ".webp") RAWRBOX_CRITICAL("Invalid intro '{}', only '.webp' format is supported!", webpPath.generic_string());
		this->_introList[webpPath.generic_string()] = {speed, cover, color};
	}
	//-------------------------

	// QUERIES ------
#ifdef _DEBUG
	void RendererBase::beginQuery(const std::string& query) {
		const Diligent::DeviceFeatures& supportedFeatures = this->device()->GetDeviceInfo().Features;
		if ((supportedFeatures.PipelineStatisticsQueries == 0U) || (supportedFeatures.DurationQueries == 0U)) return;

		std::string pipeName = fmt::format("{}::PIPELINE", query);
		std::string durationName = fmt::format("{}::DURATION", query);

		Diligent::ScopedQueryHelper* pipelineHelper = nullptr;
		Diligent::ScopedQueryHelper* durationHelper = nullptr;

		// PIPELINE QUERY -----
		const auto& fndPipeline = this->_query.find(pipeName);
		if (fndPipeline == this->_query.end()) {
			const std::string name = fmt::format("RawrBox::STATS::PIPELINE::{}", query);

			Diligent::QueryDesc queryDesc;
			queryDesc.Name = name.c_str();
			queryDesc.Type = Diligent::QUERY_TYPE_PIPELINE_STATISTICS;

			std::unique_ptr<Diligent::ScopedQueryHelper> helper = std::make_unique<Diligent::ScopedQueryHelper>(this->device(), queryDesc, 1);
			pipelineHelper = helper.get();
			this->_query[pipeName] = std::move(helper);

			this->_logger->info("Created query '{}' -> QUERY_TYPE_PIPELINE_STATISTICS", fmt::styled(query, fmt::fg(fmt::color::blue_violet)));
		} else {
			pipelineHelper = fndPipeline->second.get();
		}
		// --------------

		// DURATION QUERY -----
		const auto& fndDuration = this->_query.find(durationName);
		if (fndDuration == this->_query.end()) {
			const std::string name = fmt::format("RawrBox::STATS::DURATION::{}", query);

			Diligent::QueryDesc queryDesc;
			queryDesc.Name = name.c_str();
			queryDesc.Type = Diligent::QUERY_TYPE_DURATION;

			std::unique_ptr<Diligent::ScopedQueryHelper> helper = std::make_unique<Diligent::ScopedQueryHelper>(this->device(), queryDesc, 1);
			durationHelper = helper.get();
			this->_query[durationName] = std::move(helper);

			this->_logger->info("Created query '{}' -> QUERY_TYPE_DURATION", fmt::styled(query, fmt::fg(fmt::color::blue_violet)));
		} else {
			durationHelper = fndDuration->second.get();
		}
		// --------------

		if (pipelineHelper == nullptr || durationHelper == nullptr) {
			RAWRBOX_CRITICAL("Failed to create & begin query '{}'", query);
		}

		// Start queries ---
		pipelineHelper->Begin(this->context());
		durationHelper->Begin(this->context());
		// -----------------
	}

	void RendererBase::endQuery(const std::string& query) {
		const Diligent::DeviceFeatures& supportedFeatures = this->device()->GetDeviceInfo().Features;
		if ((supportedFeatures.PipelineStatisticsQueries == 0U) || (supportedFeatures.DurationQueries == 0U)) return;

		std::string pipeName = fmt::format("{}::PIPELINE", query);
		std::string durationName = fmt::format("{}::DURATION", query);

		const auto& fndPipeline = this->_query.find(pipeName);
		const auto& fndDuration = this->_query.find(durationName);

		if (fndPipeline->second == nullptr || fndDuration->second == nullptr) {
			RAWRBOX_CRITICAL("Failed to end query '{}', not found!", query);
		}

		// End queries ---
		Diligent::QueryDataPipelineStatistics* pipeData = &this->_pipelineData[pipeName];
		Diligent::QueryDataDuration* durationData = &this->_durationData[durationName];

		fndPipeline->second->End(this->context(), pipeData, sizeof(Diligent::QueryDataPipelineStatistics));
		fndDuration->second->End(this->context(), durationData, sizeof(Diligent::QueryDataDuration));
		// -----------------
	}
#endif
	// ----------------

	// Utils ----
	void RendererBase::setActiveCamera(rawrbox::CameraBase* camera) const {
		rawrbox::MAIN_CAMERA = camera;

		// OCCLUSION ---
		if (this->_occlusion != nullptr && camera != nullptr && this->_occlusion->getSize() != camera->getRenderTarget()->getSize())
			this->_occlusion->resize(camera->getRenderTarget()->getSize());
		// --------------------
	}

	void RendererBase::resizeCamera(const rawrbox::CameraBase& camera) {
		if (&camera == rawrbox::MAIN_CAMERA && this->_occlusion != nullptr) this->_occlusion->resize(camera.getRenderTarget()->getSize());

		for (std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>& plugin : this->_renderPlugins) {
			if (plugin.second == nullptr) continue;
			plugin.second->resizeCamera(camera);
		}
	}

	rawrbox::CameraBase* RendererBase::getActiveCamera() const { return rawrbox::MAIN_CAMERA; }
	rawrbox::CameraBase* RendererBase::getPassCamera() const { return this->_passCamera != nullptr ? this->_passCamera : rawrbox::MAIN_CAMERA; }

	rawrbox::CameraBase* RendererBase::getCamera(size_t indx) const {
		if (indx >= this->_cameras.size()) return nullptr;
		return this->_cameras[indx].get();
	}

	size_t RendererBase::totalCameras() const { return this->_cameras.size(); }

	rawrbox::Stencil* RendererBase::stencil() const { return this->_stencil.get(); }
	rawrbox::Occlusion* RendererBase::occlusion() const { return this->_occlusion.get(); }
#ifdef TRACY_ENABLE
	rawrbox::GPUProfiler* RendererBase::profiler() const { return this->_profiler.get(); }
#endif

	Diligent::IDeviceContext* RendererBase::context() const {
		Diligent::IDeviceContext* current = rawrbox::RenderThreadPool::currentContext();
		return current != nullptr ? current : this->_context.RawPtr();
	}
	Diligent::ISwapChain* RendererBase::swapChain() const { return this->_swapChain; }
	Diligent::IRenderDevice* RendererBase::device() const { return this->_device; }

	std::filesystem::path RendererBase::getShadersDirectory() const {
		return "./assets/shaders";
	}

	const Diligent::RENDER_DEVICE_TYPE& RendererBase::getRenderType() const {
		return this->_type;
	}

#ifdef _DEBUG
	// Only available on DEBUG, since it might hit performance :S
	const Diligent::QueryDataPipelineStatistics& RendererBase::getPipelineStats(const std::string& query) {
		std::string pipeName = fmt::format("{}::PIPELINE", query);
		return this->_pipelineData[pipeName];
	}
	// Only available on DEBUG, since it might hit performance :S
	const Diligent::QueryDataDuration& RendererBase::getDurationStats(const std::string& query) {
		std::string durationName = fmt::format("{}::DURATION", query);
		return this->_durationData[durationName];
	}
#endif

	const rawrbox::Vector2u& RendererBase::getSize() const { return this->_size; }

	bool RendererBase::getVSync() const { return this->_vsync; }
	void RendererBase::setVSync(bool vsync) { this->_vsync = vsync; }

	bool RendererBase::isTransparent() const { return this->_transparent; }
	void RendererBase::setTransparent(bool transparent) {
		if (this->_initialized) RAWRBOX_CRITICAL("'setTransparent' must be called before 'init'!");
		this->_transparent = transparent;
	}

	rawrbox::PickRequest RendererBase::gpuPick(const rawrbox::Vector2i& windowPos, const std::function<void(uint32_t)>& callback) {
		if (rawrbox::MAIN_CAMERA == nullptr) RAWRBOX_CRITICAL("Main camera not initialized");
		if (callback == nullptr) RAWRBOX_CRITICAL("Invalid callback");
		if (this->_GPUBlit == nullptr) RAWRBOX_CRITICAL("Renderer not initialized! Did you call 'init' ?");

		const rawrbox::Vector2u& size = rawrbox::MAIN_CAMERA->getRenderTarget()->getSize();
		const rawrbox::Vector2i max = size.cast<int>() - static_cast<int>(RB_RENDER_GPU_PICK_SAMPLE_SIZE);
		const rawrbox::Vector2i pos = rawrbox::MAIN_CAMERA->windowToTarget(windowPos.cast<float>()).cast<int>().clamp({}, max.max({}));

		const Diligent::Box region = {
		    static_cast<uint32_t>(pos.x), std::min<uint32_t>(static_cast<uint32_t>(pos.x) + RB_RENDER_GPU_PICK_SAMPLE_SIZE, size.x),
		    static_cast<uint32_t>(pos.y), std::min<uint32_t>(static_cast<uint32_t>(pos.y) + RB_RENDER_GPU_PICK_SAMPLE_SIZE, size.y)};

		std::shared_ptr<rawrbox::PickState> state = std::make_shared<rawrbox::PickState>(callback);
		const auto pick = [weak = std::weak_ptr<rawrbox::PickState>(state)](std::span<const uint8_t> pixels, uint64_t stride, const rawrbox::Vector2u& area) {
			const std::shared_ptr<rawrbox::PickState> picked = weak.lock();
			if (picked == nullptr) return;

			uint32_t best = 0;
			uint32_t id = 0;
			std::unordered_map<uint32_t, uint32_t> ids = {};

			for (size_t y = 0; y < area.y; y++) {
				for (size_t x = 0; x < area.x; x++) {
					const size_t pixelIndex = x * 4 + y * stride;

					const uint8_t r = pixels[pixelIndex];
					const uint8_t g = pixels[pixelIndex + 1];
					const uint8_t b = pixels[pixelIndex + 2];
					if ((r | g | b) == 0) continue;

					const uint32_t hashKey = rawrbox::PackUtils::toRGBA(r, g, b, 255);
					uint32_t& count = ids[hashKey];
					count++;

					// Get the average pixel
					if (count > best) {
						best = count;
						id = hashKey;
					}
				}
			}

			picked->done = true;
			picked->callback(id >> 8U);
		};

		Diligent::ITexture* tex = rawrbox::MAIN_CAMERA->getRenderTarget()->getTexture(1); // GPU pick texture
		this->_GPUBlit->read(*tex, pick, region);

		return rawrbox::PickRequest(std::move(state));
	}
	// ------

	// PICK REQUEST ------
	PickRequest::PickRequest(std::shared_ptr<rawrbox::PickState> state) : _state(std::move(state)) {}

	void PickRequest::cancel() { this->_state.reset(); }
	bool PickRequest::isPending() const { return this->_state != nullptr && !this->_state->done; }
	// ------
} // namespace rawrbox