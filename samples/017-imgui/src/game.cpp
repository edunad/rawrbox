
#include <rawrbox/imgui/manager.hpp>
#include <rawrbox/render/cameras/perspective.hpp>
#include <rawrbox/render/resources/texture.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/resources/manager.hpp>
#include <rawrbox/utils/keys.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <imgui/game.hpp>

#include <fmt/format.h>
#include <imgui.h>

#ifdef RAWRBOX_IMGUI_IMPLOT
	#include <implot.h>
#endif

#ifdef RAWRBOX_IMGUI_RICHMD
	#include <imgui_rich_md/rich_md.h>
#endif

namespace imgui {
	void Game::setupGLFW() {
#if defined(_DEBUG) && defined(RAWRBOX_SUPPORT_DX12)
		rawrbox::Window* window = rawrbox::Window::createWindow(Diligent::RENDER_DEVICE_TYPE_D3D12); // DX12 is faster on DEBUG than Vulkan, due to vulkan having extra check steps to prevent you from doing bad things
#else
		rawrbox::Window* window = rawrbox::Window::createWindow();
#endif
		window->setMonitor(-1);
		window->setTitle("IMGUI TEST");
#ifdef _DEBUG
		window->init(1600, 900, rawrbox::WindowFlags::Window::WINDOWED);
#else
		window->init(0, 0, rawrbox::WindowFlags::Window::BORDERLESS);
#endif

		window->onWindowClose += [this](auto& /*w*/) { this->shutdown(); };
	}

	void Game::init() {
		rawrbox::Window* window = rawrbox::Window::getWindow();

		// Setup renderer
		rawrbox::RendererBase* render = window->createRenderer();
		render->onIntroCompleted = [this]() { this->loadContent(); };
		render->setDrawCall([this](const rawrbox::CameraBase& /*camera*/, const rawrbox::DrawPass& pass) {
			if (pass != rawrbox::DrawPass::PASS_OVERLAY) return;
			this->drawOverlay();
		});
		// ---------------

		// Setup camera --
		rawrbox::CameraPerspective* cam = render->createCamera<rawrbox::CameraPerspective>(render->getSize());
		cam->setPos({-2.F, 5.F, -3.5F});
		cam->setAngle({0.F, rawrbox::MathUtils::toRad(-45), 0.F, 0.F});
		// ---------------

		// Mount content
		rawrbox::VFS::mount("pak01_dir.vpk");
		// ----------

		// Add loaders
		rawrbox::RESOURCES::addLoader<rawrbox::TextureLoader>();
		//  --------------

		render->init();

		// Setup ImGui
		rawrbox::IMGUISettings settings = {};
		settings.dark = true;
#ifdef RAWRBOX_IMGUI_RICHMD
		settings.onLink = [](const std::string& url) {
			fmt::print("[017-imgui] Opening '{}'\n", url);
			RichMd::OnOpenLink_Default(url);
		};
#endif

		rawrbox::IMGUIManager::init(settings);

		ImGuiStyle& style = ImGui::GetStyle();
		style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.F, 0.F, 0.F, 0.F);
		// --------------

		// Setup console
		this->_console = std::make_unique<rawrbox::Console>();
		this->_console->registerCommand(
		    "test", [](const std::vector<std::string>& /*args*/) {
			    return std::make_pair<bool, std::string>(true, "OK!");
		    },
		    "TEST DESCRIPTION", rawrbox::ConsoleFlags::CHEAT);
		// --------------
	}

	void Game::loadContent() {
		std::vector<std::pair<std::string, uint32_t>> initialContentFiles = {
		    {"./assets/textures/meow3.gif", 0},
		};

		rawrbox::RESOURCES::loadListAsync(initialContentFiles, [this]() {
			rawrbox::runOnRenderThread([this]() {
				this->contentLoaded();
			});
		});
	}

	void Game::contentLoaded() {
		if (this->_ready) return;

		this->_texture = rawrbox::RESOURCES::getFile<rawrbox::ResourceTexture>("./assets/textures/meow3.gif")->get();

		// Setup console ---
		rawrbox::Window* window = rawrbox::Window::getWindow();
		const rawrbox::Vector2f winSize = window->getSize().cast<float>();

		this->_consoleUI = std::make_unique<rawrbox::IMGUIConsole>(*this->_console);
		this->_consoleUI->setPos({0, winSize.y - 240});
		this->_consoleUI->setSize({winSize.x, 240});
		this->_consoleUI->setVisible(false);

		window->onKey += [this](rawrbox::Window& /*w*/, uint32_t key, uint32_t /*scancode*/, uint32_t action, uint32_t /*mods*/) {
			if (action != rawrbox::KEY_ACTION_DOWN || key != rawrbox::KEY_F1 || this->_consoleUI == nullptr) return;
			this->_consoleUI->setVisible(!this->_consoleUI->visible());
		};
		// ----------

		this->_ready = true;
	}

	void Game::onThreadShutdown(rawrbox::ENGINE_THREADS thread) {
		if (thread == rawrbox::ENGINE_THREADS::THREAD_RENDER) {
			this->_consoleUI.reset();
			this->_console.reset();

			rawrbox::RESOURCES::shutdown();
		}

		rawrbox::IMGUIManager::shutdown(thread);
		rawrbox::Window::shutdown(thread);
	}

	void Game::pollEvents() {
		rawrbox::Window::pollEvents();
	}

	void Game::update() {
		rawrbox::Window::update();
	}

	void Game::drawOverlay() {
		rawrbox::Stencil* stencil = rawrbox::RENDERER->stencil();
		stencil->drawText(fmt::format("FPS: {}", this->getCurrentFPS()), {static_cast<float>(stencil->getSize().x) - 15.F, 15.F}, rawrbox::Colors::White(), rawrbox::Colors::Black(), rawrbox::Alignment::Right);

		if (!this->_ready) return;

		rawrbox::IMGUIManager::clear();
		this->drawIMGUIMenu();
		rawrbox::IMGUIManager::render();
	}

	void Game::drawIMGUIMenu() {
		ImGui::DockSpaceOverViewport(ImGui::GetWindowDockID(), ImGui::GetMainViewport());

		// TEST FRAME --
		ImGui::Begin("Welcome");
		ImGui::Text("Hello Player!");
		ImGui::InputText("Name", this->_inputText.data(), 256);
		ImGui::Image(this->_texture, ImVec2(553, 358));
		ImGui::End();
		// ----------

		// TOOLBAR --
		if (ImGui::BeginMainMenuBar()) {
			if (ImGui::BeginMenu("Game")) {
				ImGui::Separator();

				if (ImGui::MenuItem("Load")) {
					fmt::print("Load\n");
				}

				if (ImGui::MenuItem("Save")) {
					fmt::print("Save\n");
				}

				ImGui::Separator();

				if (ImGui::MenuItem("Exit")) {
					fmt::print("Exit\n");
				}

				ImGui::EndMenu();
			}

			ImGui::EndMainMenuBar();
		}
		// ----------

		ImGui::ShowDemoWindow();
#ifdef RAWRBOX_IMGUI_IMPLOT
		ImPlot::ShowDemoWindow();
#endif

#ifdef RAWRBOX_IMGUI_RICHMD
		ImGui::SetNextWindowPos({720, 120}, ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize({840, 740}, ImGuiCond_FirstUseEver);
		ImGui::Begin("Markdown");
		RichMd::Render(R"(
# Hello *DEV*
Some **markdown** with `code`, a [link](https://github.com/edunad/rawrbox) and an image from the assets:

![meow](./assets/textures/meow3.gif)

| Module | Flag |
|---|---|
| ImPlot | `RAWRBOX_BUILD_RAWRBOX_IMGUI_IMPLOT` |
| imgui_rich_md | `RAWRBOX_BUILD_RAWRBOX_IMGUI_RICHMD` |

> [!TIP]
> Tippy goes here

```mermaid
flowchart LR
    A[Markdown] --> B[RichMd] --> C[rawrbox]
```)");
		ImGui::End();
#endif

		// CONSOLE --
		this->_consoleUI->draw();
		// ----------
	}

	void Game::draw() {
		rawrbox::Window::render(); // Commit primitives
	}
} // namespace imgui