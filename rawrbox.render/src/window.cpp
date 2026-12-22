

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#if GLFW_VERSION_MINOR < 2
	#error "GLFW 3.2 or later is required"
#endif // GLFW_VERSION_MINOR < 2

#if PLATFORM_LINUX
	#if RAWRBOX_USE_WAYLAND
		#include <wayland-egl.h>
		#define GLFW_EXPOSE_NATIVE_WAYLAND
	#else
		#define GLFW_EXPOSE_NATIVE_X11
		#define GLFW_EXPOSE_NATIVE_GLX
	#endif
#elif PLATFORM_MACOS
	#define GLFW_EXPOSE_NATIVE_COCOA
	#define GLFW_EXPOSE_NATIVE_NSGL
#elif PLATFORM_WIN32
	#define GLFW_EXPOSE_NATIVE_WIN32
	#define GLFW_EXPOSE_NATIVE_WGL
#endif

#if _WIN32
	#include <dwmapi.h>
	#include <uxtheme.h>
	#pragma comment(lib, "dwmapi.lib")
	#pragma comment(lib, "uxtheme.lib")
#endif

#include <rawrbox/engine/engine.hpp>
#include <rawrbox/math/matrix4x4.hpp>
#include <rawrbox/render/bindless.hpp>
#include <rawrbox/render/cameras/base.hpp>
#include <rawrbox/render/text/engine.hpp>
#include <rawrbox/render/utils/debug_draw.hpp>
#include <rawrbox/render/utils/instance.hpp>
#include <rawrbox/render/window.hpp>
#include <rawrbox/utils/string.hpp>

#include <magic_enum/magic_enum.hpp>

#include <GLFW/glfw3native.h>

namespace rawrbox {
	// PRIVATE -----

	// STATIC -----
	std::unique_ptr<rawrbox::Logger> Window::_logger = std::make_unique<rawrbox::Logger>("RawrBox-Window");

	std::vector<std::unique_ptr<rawrbox::Window>> Window::__WINDOWS = {};
	Diligent::RENDER_DEVICE_TYPE Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_UNDEFINED;
	// -------------

	// ---------------

	rawrbox::Window* Window::createWindow(Diligent::RENDER_DEVICE_TYPE render) {
		bool autoDetermine = render == Diligent::RENDER_DEVICE_TYPE_UNDEFINED || render == Diligent::RENDER_DEVICE_TYPE_COUNT;
		if (autoDetermine) {
			Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_COUNT;

			// Prefer newest API's first
#if PLATFORM_LINUX
	#if RAWRBOX_SUPPORT_VULKAN
			Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_VULKAN;
	#else
			Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_GL;
	#endif
#else
	#if RAWRBOX_SUPPORT_VULKAN
			Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_VULKAN;
	#elif RAWRBOX_SUPPORT_DX12
			Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_D3D12;
	#elif RAWRBOX_SUPPORT_DX11
			Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_D3D11;
	#else
			Window::__RENDER_TYPE = Diligent::RENDER_DEVICE_TYPE_GL;
	#endif
#endif
			if (Window::__RENDER_TYPE == Diligent::RENDER_DEVICE_TYPE_COUNT) {
				RAWRBOX_CRITICAL("Failed to automatically determine best renderer type");
			}
		} else {
			Window::__RENDER_TYPE = render;
		}

		if (render == Diligent::RENDER_DEVICE_TYPE_GL || render == Diligent::RENDER_DEVICE_TYPE_GLES) {
			rawrbox::Matrix4x4::MTX_RIGHT_HANDED = true;
		}

		Window::__WINDOWS.push_back(std::unique_ptr<rawrbox::Window>(new rawrbox::Window(Window::__RENDER_TYPE)));
		return Window::__WINDOWS.front().get();
	}

	rawrbox::Window* Window::getWindow(size_t indx) {
		if (indx > Window::__WINDOWS.size()) RAWRBOX_CRITICAL("Invalid window index '{}'", indx);
		return Window::__WINDOWS[indx].get();
	}

	void Window::pollEvents() {
		if (Window::__WINDOWS.empty()) return;

		// Check if the window should close
		for (const std::unique_ptr<rawrbox::Window>& window : Window::__WINDOWS) {
			if (glfwWindowShouldClose(window->_handle) == 0) continue;

			glfwPollEvents();
			if (!window->_requestClose) {
				window->_requestClose = true;
				window->onWindowClose(*window);
			}
			return;
		}
		// ----

		glfwWaitEvents();
	}

	void Window::shutdown(rawrbox::ENGINE_THREADS thread) {
		if (thread == rawrbox::ENGINE_THREADS::THREAD_RENDER) {
			rawrbox::DebugDraw::shutdown();
			rawrbox::InstanceUtils::shutdown();

			// SHUTDOWN FONTS ----
			rawrbox::TextEngine::shutdown();

			rawrbox::DEBUG_FONT_REGULAR = nullptr;
			rawrbox::DEBUG_FONT_BOLD = nullptr;
			rawrbox::DEBUG_FONT_ITALIC = nullptr;
			// --------------------

			// SHUTDOWN TEXTURES ----
			rawrbox::MISSING_TEXTURE.reset();
			rawrbox::MISSING_VERTEX_TEXTURE.reset();

			rawrbox::WHITE_TEXTURE.reset();
			rawrbox::BLACK_TEXTURE.reset();
			rawrbox::NORMAL_TEXTURE.reset();
			rawrbox::CHECKER_TEXTURE.reset();
			// ----------------------

			// SHUTDOWN PLUGINS ----
			rawrbox::BindlessManager::shutdown();
			rawrbox::CameraBase::shutdown();
			rawrbox::PipelineUtils::shutdown();
			// ---------------

			// SHUTDOWN RENDERERS ----
			for (const std::unique_ptr<rawrbox::Window>& window : Window::__WINDOWS) {
				window->_renderer.reset();
			}
			// ---------------------

			Window::_logger->debug("Thread 'rawrbox:render' shutdown complete");
			return;
		}

		Window::__WINDOWS.clear();

		glfwPostEmptyEvent();
		glfwTerminate();

		Window::_logger->debug("Thread 'rawrbox:input' shutdown complete");
		Window::_logger.reset();
	}

	void Window::update() {
		for (const std::unique_ptr<rawrbox::Window>& win : Window::__WINDOWS) {
			win->_keys.reset();
			win->_buttons.reset();

			if (win->_renderer == nullptr) continue;

			Window::setActiveRenderer(win->_renderer.get());
			win->_renderer->update();
		}
	}

	void Window::render() {
		for (std::unique_ptr<rawrbox::Window>& win : Window::__WINDOWS) {
			if (win->_renderer == nullptr) continue;

			Window::setActiveRenderer(win->_renderer.get());
			win->_renderer->render();
		}
	}

	void Window::setActiveRenderer(rawrbox::RendererBase* r) {
		rawrbox::RENDERER = r;
	}

	// NOLINTBEGIN(cppcoreguidelines-pro-type-cstyle-cast)
	static rawrbox::Window& glfwHandleToRenderer(GLFWwindow* ptr) {
		return *static_cast<rawrbox::Window*>(glfwGetWindowUserPointer(ptr));
	}

	static void glfw_errorCallback(int error, const char* description) {
		fmt::print("[RawrBox-Window] GLFW error {}: {}\n", error, description);
	}
	// NOLINTEND(cppcoreguidelines-pro-type-cstyle-cast)
	// --------------------------

	Window::~Window() { this->destroy(); }
	Window::Window(Diligent::RENDER_DEVICE_TYPE type) : _renderType(type) {
		int count = 0;
		GLFWmonitor* const* monitors = glfwGetMonitors(&count);

		for (int i = 0; i < count; i++) {
			const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
			this->_screenSizes[i] = {static_cast<uint32_t>(mode->width), static_cast<uint32_t>(mode->height)};
		}
	}

	void Window::init(uint32_t width, uint32_t height, uint32_t flags) {
		if (rawrbox::RENDER_THREAD_ID == std::this_thread::get_id()) RAWRBOX_CRITICAL("'init' should be called inside engine's 'setupGLFW'!");

		int APIHint = GLFW_NO_API;
#ifndef _WIN32
		if (this->_renderType == Diligent::RENDER_DEVICE_TYPE_GL) {
			// On platforms other than Windows Diligent Engine
			// attaches to existing OpenGL context
			APIHint = GLFW_OPENGL_API;
		}
#endif

		glfwSetErrorCallback(glfw_errorCallback);
		if (glfwInit() == 0) RAWRBOX_CRITICAL("Failed to initialize glfw");

		glfwWindowHint(GLFW_CLIENT_API, APIHint); // Disable opengl
		if (APIHint == GLFW_OPENGL_API) {
			// We need compute shaders, so request OpenGL 4.2 at least
			glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
			glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
		}
		// -------------

		std::unordered_map<int, int> properties = {};

		// Monitor selection ----
		GLFWmonitor* mon = glfwGetPrimaryMonitor();
		if (this->_settings.monitor >= 0) {
			int monitorscount = 0;
			GLFWmonitor** monitors = glfwGetMonitors(&monitorscount);
			if (this->_settings.monitor < monitorscount) mon = monitors[this->_settings.monitor];
		}

		if (mon == nullptr) RAWRBOX_CRITICAL("Failed to get primary window");
		// ----------------------------

		// Fullscreen / borderless
		const GLFWvidmode* mode = glfwGetVideoMode(mon);

		uint32_t vidW = static_cast<uint32_t>(mode->width);
		uint32_t vidH = static_cast<uint32_t>(mode->height);

		bool windowed = (flags & WindowFlags::Window::WINDOWED) > 0;
		bool borderless = (flags & WindowFlags::Window::BORDERLESS) > 0;
		bool fullscreen = (flags & WindowFlags::Window::FULLSCREEN) > 0;

		if (!fullscreen && !windowed && !borderless) RAWRBOX_CRITICAL("Window flag attribute missing");
		if ((windowed && (borderless || fullscreen)) || (borderless && (windowed || fullscreen)) || (fullscreen && (windowed || borderless))) RAWRBOX_CRITICAL("Only one window flag attribute can be selected");
		if (borderless || fullscreen || (width >= vidW || height >= vidH)) {
			width = vidW;
			height = vidH;
		}
		// -----------

		// Set transparent
		bool transparent = (flags & WindowFlags::Features::TRANSPARENT_BUFFER) > 0;
		if (transparent) glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
		// ----

		// Window properties
		properties[GLFW_VISIBLE] = 0;
		properties[GLFW_FOCUS_ON_SHOW] = 0; // Focused after the black paint
		properties[GLFW_RESIZABLE] = (flags & WindowFlags::Features::RESIZABLE) > 0 ? 1 : 0;
		properties[GLFW_DECORATED] = borderless || fullscreen || transparent ? 0 : 1;
		for (const std::pair<const int, int>& pair : properties) {
			glfwWindowHint(pair.first, pair.second);
		}
		// ------

#ifdef _DEBUG
		std::string renderTypeName = std::string(magic_enum::enum_name(this->_renderType));
		this->_settings.title += fmt::format(" - {}", rawrbox::StrUtils::replace(renderTypeName, "RENDER_DEVICE_TYPE_", ""));
#endif

		GLFWwindow* glfwHandle = glfwCreateWindow(width, height, this->_settings.title.c_str(), windowed || borderless ? nullptr : mon, nullptr);
		if (glfwHandle == nullptr) RAWRBOX_CRITICAL("Failed to initialize window [{} - {}x{}]", this->_settings.title, width, height);

		this->_handle = glfwHandle;
		glfwSetWindowUserPointer(glfwHandle, this);

		// Create cursor
		this->setCursor(GLFW_ARROW_CURSOR);
		// -------------

		// Center window
		int monx = 0;
		int mony = 0;
		glfwGetMonitorPos(mon, &monx, &mony);

		if (this->_settings.pos == -1) {
			if (windowed || transparent) {
				this->_settings.pos = {monx + static_cast<int>(mode->width / 2 - width / 2), mony + static_cast<int>(mode->height / 2 - height / 2)}; // Center
			} else {
				this->_settings.pos = {monx, mony}; // Top corner
			}
		}

		glfwSetWindowPos(glfwHandle, this->_settings.pos.x, this->_settings.pos.y);
		// ------

#ifdef WIN32
		// ICON ----
		HANDLE hIcon = LoadIconW(GetModuleHandleW(nullptr), L"GLFW_ICON");
		if (hIcon == nullptr) {
			// No user-provided icon found, load default icon
			hIcon = LoadIcon(nullptr, IDI_WINLOGO);
		}

		HWND hwnd = glfwGetWin32Window(glfwHandle);
		::SendMessage(hwnd, WM_SETICON, ICON_SMALL, std::bit_cast<LPARAM>(hIcon));
		::SendMessage(hwnd, WM_SETICON, ICON_BIG, std::bit_cast<LPARAM>(hIcon));
		// -----------

		// DARK THEME ---
		const BOOL isDarkMode = TRUE;
		DwmSetWindowAttribute(hwnd, DWMWINDOWATTRIBUTE::DWMWA_USE_IMMERSIVE_DARK_MODE, &isDarkMode, sizeof(isDarkMode));
		// ------------

		// Backdrop ----
		DWM_BLURBEHIND bb = {
		    .dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION,
		    .fEnable = TRUE,
		    .hRgnBlur = CreateRectRgn(0, 0, -1, -1),
		};
		DwmEnableBlurBehindWindow(hwnd, &bb);

		BOOL value = transparent ? FALSE : TRUE;

		DwmSetWindowAttribute(hwnd, DWMWA_USE_HOSTBACKDROPBRUSH, &value, sizeof(value));
		DWM_SYSTEMBACKDROP_TYPE backdrop_type = transparent ? DWMSBT_NONE : DWMSBT_MAINWINDOW;
		DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop_type, sizeof(backdrop_type));
		// ---------------

		// Black until the first frame ----
		RECT rect = {};
		GetClientRect(hwnd, &rect);

		HDC dc = GetDC(hwnd);
		HDC paint = nullptr;

		HPAINTBUFFER buffer = BeginBufferedPaint(dc, &rect, BPBF_TOPDOWNDIB, nullptr, &paint);

		FillRect(paint, &rect, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
		BufferedPaintSetAlpha(buffer, nullptr, 255);

		// ---------------
#endif
		// ---------------

		glfwShowWindow(glfwHandle);

#ifdef WIN32
		EndBufferedPaint(buffer, TRUE);
		ReleaseDC(hwnd, dc);
#endif

		glfwFocusWindow(glfwHandle);
		this->_hasFocus = glfwGetWindowAttrib(glfwHandle, GLFW_FOCUSED) == GLFW_TRUE;

		glfwSetKeyCallback(this->_handle, this->callbacks_key);
		glfwSetCharCallback(this->_handle, this->callbacks_char);
		glfwSetScrollCallback(this->_handle, this->callbacks_scroll);
		glfwSetWindowSizeCallback(this->_handle, this->callbacks_resize);
		glfwSetWindowFocusCallback(this->_handle, this->callbacks_focus);
		glfwSetWindowPosCallback(this->_handle, this->callbacks_pos);
		glfwSetCursorPosCallback(this->_handle, this->callbacks_mouseMove);
		glfwSetMouseButtonCallback(this->_handle, this->callbacks_mouseKey);
		glfwSetWindowCloseCallback(this->_handle, this->callbacks_windowClose);

		// Initialize renderer
		this->_settings.flags = flags;
		this->_settings.size = {width, height};
		// -------------------
	}

	void Window::setMonitor(int monitor) {
		this->_settings.monitor = monitor;
	}

	void Window::setTitle(const std::string& title) {
		this->_settings.title = title;
		if (this->_handle != nullptr) glfwSetWindowTitle(this->_handle, this->_settings.title.c_str());
	}

	void Window::setOpacity(float opacity) {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");
		glfwSetWindowOpacity(this->_handle, opacity);
	}

#ifdef _WIN32
	void Window::alert() { // Blink application
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");
		HWND hwnd = glfwGetWin32Window(this->_handle);

		// Set up the FLASHWINFO structure
		FLASHWINFO fi;
		fi.cbSize = sizeof(FLASHWINFO);
		fi.hwnd = hwnd;
		fi.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
		fi.uCount = 0;
		fi.dwTimeout = 0;

		// Start flashing the taskbar icon
		FlashWindowEx(&fi);
	}
#endif

	// CURSOR ------
	void Window::hideCursor(bool hidden) {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");
		glfwSetInputMode(this->_handle, GLFW_CURSOR, hidden ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL);
	}

	void Window::setCursor(uint32_t cursor) {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");
		if (this->_cursor != nullptr) glfwDestroyCursor(this->_cursor); // Delete old one
		GLFWcursor* icon = glfwCreateStandardCursor(cursor);
		this->_cursor = icon;

		glfwSetCursor(this->_handle, icon);
	}

	void Window::setCursor(const std::array<uint8_t, 1024>& cursor) {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");
		if (cursor.empty()) RAWRBOX_CRITICAL("Cursor pixels cannot be empty");

		std::memcpy(this->_cursorPixels.data(), cursor.data(), cursor.size() * sizeof(uint8_t));
		if (this->_cursor != nullptr) glfwDestroyCursor(this->_cursor); // Delete old one

		GLFWimage image = {};
		image.pixels = this->_cursorPixels.data();
		image.width = 16;
		image.height = 16;

		GLFWcursor* icon = glfwCreateCursor(&image, 0, 0);
		this->_cursor = icon;

		glfwSetCursor(this->_handle, icon);
	}
	// -------------------

	// ------UTILS
	void Window::close() {
		if (this->_handle == nullptr) return;

		glfwSetWindowShouldClose(this->_handle, 1);
		glfwPostEmptyEvent();
	}

	void Window::destroy() {
		if (this->_handle != nullptr) {
			glfwDestroyWindow(this->_handle);
			this->_handle = nullptr;
		}

		if (this->_cursor != nullptr) {
			glfwDestroyCursor(this->_cursor);
			this->_cursor = nullptr;
		}
	}

	const rawrbox::Vector2u& Window::getSize() const {
		return this->_settings.size;
	}

	void Window::setPos(const rawrbox::Vector2i& pos) {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");

		glfwSetWindowPos(this->_handle, pos.x, pos.y);
		this->_settings.pos = pos;
	}

	const rawrbox::Vector2i& Window::getPos() const {
		return this->_settings.pos;
	}

	rawrbox::Vector2u Window::getMonitorSize() const {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");

		GLFWmonitor* w = this->getWindowMonitor();
		if (w == nullptr) RAWRBOX_CRITICAL("Failed to find screen dimensions");

		const GLFWvidmode* vidmode = glfwGetVideoMode(w);
		return {static_cast<uint32_t>(vidmode->width), static_cast<uint32_t>(vidmode->height)};
	}

	float Window::getAspectRatio() const {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");
		rawrbox::Vector2f ret = this->getSize().cast<float>();

		return ret.x / ret.y;
	}

	rawrbox::Vector2i Window::getMousePos() const {
		const uint64_t packed = this->_mousePos.load();
		return {static_cast<int32_t>(static_cast<uint32_t>(packed >> 32U)), static_cast<int32_t>(static_cast<uint32_t>(packed & 0xFFFFFFFFU))};
	}

	uint32_t Window::getWindowFlags() const {
		return this->_settings.flags;
	}

	GLFWwindow* Window::getGLFWHandle() const { return this->_handle; }

	Diligent::NativeWindow Window::getHandle() const {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");
		// Get native window ----
#if PLATFORM_WIN32
		Diligent::Win32NativeWindow window{glfwGetWin32Window(this->_handle)};
#endif

#if PLATFORM_LINUX
		Diligent::LinuxNativeWindow window;
		window.WindowId = glfwGetX11Window(this->_handle);
		window.pDisplay = glfwGetX11Display();
		if (this->_renderType == Diligent::RENDER_DEVICE_TYPE_GL)
			glfwMakeContextCurrent(this->_handle);
#endif

#if PLATFORM_MACOS
		Diligent::MacOSNativeWindow window;
		if (this->_renderType == Diligent::RENDER_DEVICE_TYPE_GL)
			glfwMakeContextCurrent(this->_handle);
		else
			window.pNSView = GetNSWindowView(this->_handle);
#endif
		// ------------
		return window;
	}

	rawrbox::RendererBase& Window::getRenderer() const { return *this->_renderer; }

	bool Window::isKeyDown(int key) const { return this->_keys.isDown(key); }
	bool Window::isMouseDown(int key) const { return this->_buttons.isDown(key); }

	bool Window::isKeyPressed(int key) const { return this->_keys.isPressed(key); }
	bool Window::isKeyReleased(int key) const { return this->_keys.isReleased(key); }
	bool Window::isMousePressed(int key) const { return this->_buttons.isPressed(key); }
	bool Window::isMouseReleased(int key) const { return this->_buttons.isReleased(key); }

	void Window::injectMouseButton(int key, bool down) { this->_buttons.inject(key, down); }

	const std::unordered_map<int, rawrbox::Vector2u>& Window::getScreenSizes() const {
		return this->_screenSizes;
	}

	bool Window::hasFocus() const {
		return this->_hasFocus;
	}
	// --------------------

	// ------EVENTS
	void Window::callbacks_windowClose(GLFWwindow* whandle) {
		rawrbox::Window& window = glfwHandleToRenderer(whandle);

		glfwSetWindowShouldClose(whandle, 1);
		glfwPostEmptyEvent();

		window._requestClose = true;
		window.onWindowClose(window);
	}

	void Window::callbacks_resize(GLFWwindow* whandle, int width, int height) {
		rawrbox::Window& window = glfwHandleToRenderer(whandle);
		if (width == 0 && height == 0) return; // Minimized

		window._settings.size = {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
		rawrbox::runOnRenderThread([&window]() {
			window.onResize(window, window._settings.size, window.getMonitorSize());
		});
	}

	void Window::callbacks_key(GLFWwindow* whandle, int key, int scancode, int action, int mods) {
		if (key < 0) return;

		rawrbox::Window& window = glfwHandleToRenderer(whandle);
		if (action == GLFW_PRESS) window._keys.press(key);
		if (action == GLFW_RELEASE) window._keys.release(key);

		rawrbox::runOnRenderThread([key, scancode, action, mods, &window]() {
			window.onKey(window,
			    static_cast<uint32_t>(key),
			    static_cast<uint32_t>(scancode),
			    static_cast<uint32_t>(action),
			    static_cast<uint32_t>(mods));
		});
	}

	void Window::callbacks_mouseKey(GLFWwindow* whandle, int button, int action, int mods) {
		if (button < 0) return;

		rawrbox::Window& window = glfwHandleToRenderer(whandle);
		if (action == GLFW_PRESS) window._buttons.press(button);
		if (action == GLFW_RELEASE) window._buttons.release(button);

		const rawrbox::Vector2i pos = window.getMousePos();
		rawrbox::runOnRenderThread([button, action, mods, pos, &window]() {
			window.onMouseKey(window,
			    pos,
			    static_cast<uint32_t>(button),
			    static_cast<uint32_t>(action),
			    static_cast<uint32_t>(mods));
		});
	}

	void Window::callbacks_char(GLFWwindow* whandle, unsigned int ch) {
		rawrbox::Window& window = glfwHandleToRenderer(whandle);
		rawrbox::runOnRenderThread([&window, ch]() {
			window.onChar(window, ch);
		});
	}

	void Window::callbacks_scroll(GLFWwindow* whandle, double x, double y) {
		rawrbox::Window& window = glfwHandleToRenderer(whandle);
		const rawrbox::Vector2i pos = window.getMousePos();

		rawrbox::runOnRenderThread([x, y, pos, &window]() {
			window.onMouseScroll(window, pos, {static_cast<int>(x * 10), static_cast<int>(y * 10)});
		});
	}

	void Window::callbacks_mouseMove(GLFWwindow* whandle, double x, double y) {
		rawrbox::Window& window = glfwHandleToRenderer(whandle);

		const rawrbox::Vector2i pos = {static_cast<int>(x), static_cast<int>(y)};
		window._mousePos = (static_cast<uint64_t>(static_cast<uint32_t>(pos.x)) << 32U) | static_cast<uint32_t>(pos.y);

		rawrbox::runOnRenderThread([pos, &window]() {
			window.onMouseMove(window, pos);
		});
	}

	void Window::callbacks_focus(GLFWwindow* whandle, int focus) {
		rawrbox::Window& window = glfwHandleToRenderer(whandle);
		const bool focused = focus == GLFW_TRUE;
		window._hasFocus = focused;

		rawrbox::runOnRenderThread([&window, focused]() {
			window.onFocus(window, focused);
		});
	}

	void Window::callbacks_pos(GLFWwindow* whandle, int x, int y) {
		rawrbox::Window& window = glfwHandleToRenderer(whandle);

		window._settings.pos = {x, y};
		rawrbox::runOnRenderThread([&window]() {
			window.onWindowMove(window, window._settings.pos);
		});
	}

	// Adapted from : https://github.com/glfw/glfw/pull/2220/files
	GLFWmonitor* Window::getWindowMonitor() const {
		if (this->_handle == nullptr) RAWRBOX_CRITICAL("Invalid window handle");

		int monitorCount = 0;
		GLFWmonitor** monitors = glfwGetMonitors(&monitorCount);
		if (monitorCount == 1) return monitors[0];

		GLFWmonitor* result = nullptr;
		const GLFWvidmode* vidmode = nullptr;

		rawrbox::AABBi windowRect = {};
		glfwGetWindowPos(this->_handle, &windowRect.pos.x, &windowRect.pos.y);
		glfwGetWindowSize(this->_handle, &windowRect.size.x, &windowRect.size.y);

		rawrbox::AABBi scratchRect = {};
		rawrbox::AABBi overlapRect = {};
		glfwGetWindowFrameSize(this->_handle, &scratchRect.pos.x, &scratchRect.pos.y,
		    &scratchRect.size.x, &scratchRect.size.y);

		windowRect.pos.x -= scratchRect.pos.x;
		windowRect.pos.y -= scratchRect.pos.y;
		windowRect.size.x += scratchRect.pos.x + scratchRect.size.x;
		windowRect.size.y += scratchRect.pos.y + scratchRect.size.y;

		size_t overlapMonitor = 0;
		size_t totalMonitors = static_cast<size_t>(monitorCount);
		uint32_t currentDim = 0;
		uint32_t overlapDim = 0;

		for (size_t i = 0; i < totalMonitors; i++) {
			rawrbox::AABBi monitorRect = {};
			glfwGetMonitorPos(monitors[i], &monitorRect.pos.x, &monitorRect.pos.y);

			vidmode = glfwGetVideoMode(monitors[i]);
			monitorRect.size.x = vidmode->width;
			monitorRect.size.y = vidmode->height;

			scratchRect = rawrbox::AABBi::intersects(windowRect, monitorRect);

			currentDim = scratchRect.size.x * scratchRect.size.y;
			overlapDim = overlapRect.size.x * overlapRect.size.y;

			if (currentDim > 0 && currentDim > overlapDim) {
				overlapRect = scratchRect;
				overlapMonitor = i;
			}
		}

		if (overlapMonitor >= 0) result = monitors[overlapMonitor];
		return result;
	}
	// --------------------

} // namespace rawrbox