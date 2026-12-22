#pragma once

#include <rawrbox/math/color.hpp>
#include <rawrbox/math/vector2.hpp>
#include <rawrbox/render/cameras/base.hpp>
#include <rawrbox/render/enums/draw.hpp>
#include <rawrbox/render/occlusion.hpp>
#include <rawrbox/render/plugins/base.hpp>
#include <rawrbox/render/profiler.hpp>
#include <rawrbox/render/stencil.hpp>
#include <rawrbox/render/textures/utils/blit.hpp>
#include <rawrbox/render/threading/render_thread_pool.hpp>
#include <rawrbox/utils/logger.hpp>
#include <rawrbox/utils/string.hpp>

#include <RefCntAutoPtr.hpp>
#include <ScopedQueryHelper.hpp>

#include <DeviceContext.h>
#include <RenderDevice.h>
#include <SwapChain.h>
#include <fmt/printf.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace rawrbox {
	class TextureWEBP;
	struct RawrboxIntro {
	public:
		std::shared_ptr<rawrbox::TextureWEBP> texture = nullptr;

		float speed = 1.F;
		bool cover = false;
		rawrbox::Colorf background = rawrbox::Colors::Black();

		RawrboxIntro(float _speed = 1.F, bool _cover = true, const rawrbox::Colorf& _color = rawrbox::Colors::Black()) : speed(_speed), cover(_cover), background(_color) {}
		[[nodiscard]] bool isValid() const { return this->texture != nullptr; }
	};

	using RenderPluginList = std::vector<std::pair<std::string, std::unique_ptr<rawrbox::RenderPlugin>>>; // Sorted by priority

	// GPU PICKING ---
	struct PickState {
		std::function<void(uint32_t)> callback = nullptr;
		bool done = false;
	};

	class PickRequest {
	protected:
		std::shared_ptr<rawrbox::PickState> _state = nullptr;

	public:
		PickRequest() = default;
		explicit PickRequest(std::shared_ptr<rawrbox::PickState> state);
		PickRequest(const PickRequest&) = delete;
		PickRequest& operator=(const PickRequest&) = delete;
		PickRequest(PickRequest&&) noexcept = default;
		PickRequest& operator=(PickRequest&&) noexcept = default;
		~PickRequest() = default;

		void cancel();
		[[nodiscard]] bool isPending() const;
	};
	// ---------------

	template <typename T>
	concept ParallelRender = requires(const T& call) {
		call == nullptr;
		call->draw();
	};

	class RendererBase {
	protected:
		// PLUGINS -----
		rawrbox::RenderPluginList _renderPlugins = {};
		// --------------

#ifdef _DEBUG
		// QUERIES ---
		std::unordered_map<std::string, std::unique_ptr<Diligent::ScopedQueryHelper>> _query = {};

		std::unordered_map<std::string, Diligent::QueryDataPipelineStatistics> _pipelineData = {};
		std::unordered_map<std::string, Diligent::QueryDataDuration> _durationData = {};
		// -------
#endif

		// INTRO ---
		std::atomic<bool> _introComplete = false;
		bool _skipIntros = false;

		rawrbox::RawrboxIntro* _currentIntro = nullptr;
		std::map<std::string, rawrbox::RawrboxIntro> _introList = {{"./assets/textures/rawrbox.webp", {1.4F, false}}}; // rawrbox intro, always the first
		//----

		std::function<void(const rawrbox::CameraBase&, const rawrbox::DrawPass&)> _drawCall = nullptr;
		std::function<void(const rawrbox::CameraBase&, const rawrbox::DrawPass&)> _tempRender = nullptr;

		rawrbox::Colorf _clearColor = rawrbox::Colors::Black();

		rawrbox::Vector2u _size = {};
		rawrbox::Vector2u _monitorSize = {};

		Diligent::NativeWindow _window = {};

		bool _vsync = false;
		bool _transparent = false;
		bool _initialized = false;

		uint32_t _renderThreads = 0;

		std::vector<std::function<void()>> _precompile = {}; // Materials built at the end of init

		Diligent::RENDER_DEVICE_TYPE _type = Diligent::RENDER_DEVICE_TYPE_UNDEFINED;

		// HANDLES ---
		Diligent::RefCntAutoPtr<Diligent::IDeviceContext> _context;
		Diligent::RefCntAutoPtr<Diligent::ISwapChain> _swapChain;
		Diligent::RefCntAutoPtr<Diligent::IRenderDevice> _device;
		Diligent::RefCntAutoPtr<Diligent::IEngineFactory> _engineFactory;
		// ----

		// OTHER HANDLES
		std::unique_ptr<rawrbox::Logger> _logger = std::make_unique<rawrbox::Logger>("RawrBox-Renderer");
		std::unique_ptr<rawrbox::Stencil> _stencil = nullptr;
		std::unique_ptr<rawrbox::Occlusion> _occlusion = nullptr;
		std::unique_ptr<rawrbox::TextureBLIT> _GPUBlit = nullptr;
		std::unique_ptr<rawrbox::RenderThreadPool> _threadPool = nullptr;

#ifdef TRACY_ENABLE
		std::unique_ptr<rawrbox::GPUProfiler> _profiler = nullptr;
#endif
		// -------------

		// CAMERAS ---
		std::vector<std::unique_ptr<rawrbox::CameraBase>> _cameras = {};
		rawrbox::CameraBase* _passCamera = nullptr; // Current camera in the render pass
		// ----------

		// INTRO ------
		virtual void playIntro();
		virtual void introComplete();
		// ----------------

#ifdef _DEBUG
		// QUERIES ------
		virtual void beginQuery(const std::string& query);
		virtual void endQuery(const std::string& query);
		// ----------------
#endif
		virtual void clear();
		virtual void frame();

		template <typename T>
		static void render(const void* call) {
			const T& calldraw = *static_cast<const T*>(call);
			if (calldraw == nullptr) return;

			if constexpr (requires { calldraw->isUploaded(); }) {
				if (!calldraw->isUploaded()) return;
			}

			calldraw->draw();
		}

		virtual void addDeferredContexts(std::vector<Diligent::IDeviceContext*>& contexts);

	public:
		std::function<void()> onIntroCompleted = nullptr;
		std::function<std::pair<uint32_t, uint32_t>()> overrideHEAP = nullptr;

		RendererBase(Diligent::RENDER_DEVICE_TYPE type, Diligent::NativeWindow window, const rawrbox::Vector2u& size, const rawrbox::Vector2u& monitorSize, const rawrbox::Colorf& clearColor = rawrbox::Colors::Black());
		RendererBase(const RendererBase&) = delete;
		RendererBase(RendererBase&&) = delete;
		RendererBase& operator=(const RendererBase&) = delete;
		RendererBase& operator=(RendererBase&&) = delete;
		virtual ~RendererBase();

		virtual void init(Diligent::DeviceFeatures features = {});
		virtual void resize(const rawrbox::Vector2u& size, const rawrbox::Vector2u& monitorSize);

		// PLUGINS ---------------------------
		template <typename T = rawrbox::RenderPlugin, typename... CallbackArgs>
			requires(std::derived_from<T, rawrbox::RenderPlugin>)
		T* addPlugin(CallbackArgs&&... args) {
			if (this->_initialized) RAWRBOX_CRITICAL("'addPlugin' must be called before 'init'!");
			std::unique_ptr<T> renderPass = std::make_unique<T>(std::forward<CallbackArgs>(args)...);

			std::string id = renderPass->getID();
			if (this->hasPlugin(id)) RAWRBOX_CRITICAL("Plugin '{}' already registered!", id);

			T* pass = renderPass.get();
			const auto& order = std::ranges::upper_bound(this->_renderPlugins, pass->getPriority(), {}, [](const auto& plugin) { return plugin.second->getPriority(); });
			this->_renderPlugins.emplace(order, id, std::move(renderPass));
			this->_logger->info("Registered renderer plugin '{}'", id);

			return pass;
		}

		template <typename T = rawrbox::RenderPlugin>
			requires(std::derived_from<T, rawrbox::RenderPlugin>)
		[[nodiscard]] T* getPlugin(const std::string& id) const {
			const auto& fnd = std::ranges::find_if(this->_renderPlugins, [&id](const auto& plugin) {
				return plugin.first == id;
			});

			if (fnd == this->_renderPlugins.end()) return nullptr;
			return dynamic_cast<T*>(fnd->second.get());
		}

		[[nodiscard]] virtual bool hasPlugin(const std::string& plugin) const;
		[[nodiscard]] virtual const rawrbox::RenderPluginList& getPlugins() const;
		// -----------------------------------

		// MATERIALS ---
		// Compiles the materials' pipelines behind the intro, instead of when their first model uploads
		template <typename... M>
		void precompile() {
			if (this->_initialized) RAWRBOX_CRITICAL("'precompile' must be called before 'init'!");
			(this->_precompile.emplace_back([]() { M().init(); }), ...);
		}
		// ------

		virtual void setDrawCall(std::function<void(const rawrbox::CameraBase&, const rawrbox::DrawPass&)> call);

		virtual void update();
		virtual void render();

		virtual void setRenderThreads(uint32_t threads);
		[[nodiscard]] virtual uint32_t getRenderThreads() const;

		virtual void parallelRender(uint32_t count, const rawrbox::RenderThreadPool::RecordFunc& record, std::span<const uint32_t> weights = {}, uint32_t grain = 1U);

		template <typename... T>
			requires(sizeof...(T) > 0 && (rawrbox::ParallelRender<T> && ...))
		void parallelRender(const std::array<uint32_t, sizeof...(T)>& weights, const T&... drawables) {
			using DrawFn = void (*)(const void*);
			const std::array<std::pair<const void*, DrawFn>, sizeof...(T)> items = {std::pair<const void*, DrawFn>{&drawables, &RendererBase::render<T>}...};

			this->parallelRender(
			    static_cast<uint32_t>(items.size()), [&items](Diligent::IDeviceContext& /*context*/, uint32_t begin, uint32_t end) {
				    for (uint32_t i = begin; i < end; i++) {
					    items[i].second(items[i].first);
				    }
			    },
			    weights);
		}

		template <typename... T>
			requires(sizeof...(T) > 0 && (rawrbox::ParallelRender<T> && ...))
		void parallelRender(const T&... drawables) {
			this->parallelRender(std::array<uint32_t, sizeof...(T)>{}, drawables...);
		}

		[[nodiscard]] virtual rawrbox::RenderThreadPool* threadPool() const;

		// INTRO ------
		void skipIntros(bool skip); // :(
		void addIntro(const std::filesystem::path& webpPath, float speed = 1.F, bool cover = false, const rawrbox::Colorf& color = rawrbox::Colors::Black());
		// ----------------

		// CAMERA ------
		template <class T = rawrbox::CameraBase, typename... CallbackArgs>
		T* createCamera(CallbackArgs&&... args) {
			if (this->_initialized) RAWRBOX_CRITICAL("'createCamera' must be called before initializing the renderer!");
			std::unique_ptr<T> camera = std::make_unique<T>(std::forward<CallbackArgs>(args)...);

			T* cameraPtr = camera.get();
			this->_cameras.push_back(std::move(camera));
			return dynamic_cast<T*>(cameraPtr);
		}

		virtual void setActiveCamera(rawrbox::CameraBase* camera) const;
		virtual void resizeCamera(const rawrbox::CameraBase& camera);
		[[nodiscard]] virtual rawrbox::CameraBase* getActiveCamera() const;
		[[nodiscard]] virtual rawrbox::CameraBase* getPassCamera() const;

		[[nodiscard]] virtual rawrbox::CameraBase* getCamera(size_t indx) const;
		[[nodiscard]] virtual size_t totalCameras() const;
		// ----------------

		// Utils ----
		[[nodiscard]] virtual rawrbox::Stencil* stencil() const;
		[[nodiscard]] virtual rawrbox::Occlusion* occlusion() const;
#ifdef TRACY_ENABLE
		[[nodiscard]] virtual rawrbox::GPUProfiler* profiler() const;
#endif

		// WARNING: NOT THREAD SAFE!!
		[[nodiscard]] virtual Diligent::IDeviceContext* context() const;
		// WARNING: NOT THREAD SAFE!!
		[[nodiscard]] virtual Diligent::ISwapChain* swapChain() const;
		// WARNING: NOT THREAD SAFE!!
		[[nodiscard]] virtual Diligent::IRenderDevice* device() const;

		[[nodiscard]] virtual std::filesystem::path getShadersDirectory() const;
		[[nodiscard]] virtual const Diligent::RENDER_DEVICE_TYPE& getRenderType() const;

#ifdef _DEBUG
		[[nodiscard]] virtual const Diligent::QueryDataPipelineStatistics& getPipelineStats(const std::string& query);
		[[nodiscard]] virtual const Diligent::QueryDataDuration& getDurationStats(const std::string& query);
#endif

		[[nodiscard]] virtual const rawrbox::Vector2u& getSize() const;

		[[nodiscard]] virtual bool getVSync() const;
		virtual void setVSync(bool vsync);

		[[nodiscard]] virtual bool isTransparent() const;
		virtual void setTransparent(bool transparent);

		[[nodiscard]] virtual rawrbox::PickRequest gpuPick(const rawrbox::Vector2i& windowPos, const std::function<void(uint32_t)>& callback);
		//  ------
	};
} // namespace rawrbox