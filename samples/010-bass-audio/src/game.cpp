
#include <rawrbox/bass/manager.hpp>
#include <rawrbox/bass/resources/sound.hpp>
#include <rawrbox/render/cameras/orbit.hpp>
#include <rawrbox/render/models/utils/mesh.hpp>
#include <rawrbox/render/resources/font.hpp>
#include <rawrbox/resources/manager.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <bass_test/game.hpp>

namespace bass_test {

	void Game::setupGLFW() {
#if defined(_DEBUG) && defined(RAWRBOX_SUPPORT_DX12)
		rawrbox::Window* window = rawrbox::Window::createWindow(Diligent::RENDER_DEVICE_TYPE_D3D12); // DX12 is faster on DEBUG than Vulkan, due to vulkan having extra check steps to prevent you from doing bad things
#else
		rawrbox::Window* window = rawrbox::Window::createWindow();
#endif
		window->setMonitor(-1);
		window->setTitle("BASS AUDIO TEST");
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
			if (pass == rawrbox::DrawPass::PASS_WORLD) {
				this->drawWorld();
			} else {
				this->drawOverlay();
			}
		});
		// ---------------

		// Setup camera
		rawrbox::CameraOrbit* cam = render->createCamera<rawrbox::CameraOrbit>(*window);
		cam->setPos({0.F, 5.F, -5.F});
		cam->setAngle({0.F, rawrbox::MathUtils::toRad(-45), 0.F, 0.F});
		cam->canUseKeyboard([]() { return true; });
		cam->canUseMouse([]() { return true; });
		// --------------

		// Mount content
		rawrbox::VFS::mount("pak01_dir.vpk");
		// ----------

		// Add loaders
		rawrbox::RESOURCES::addLoader<rawrbox::FontLoader>();
		rawrbox::RESOURCES::addLoader<rawrbox::BASSLoader>();
		// --------------

		// Pre-compile shaders before content load
		render->precompile<rawrbox::MaterialUnlit, rawrbox::MaterialText3D>();
		// ---------------------------------------

		render->init();
	}

	void Game::loadContent() {
		std::vector<std::pair<std::string, uint32_t>> initialContentFiles = {
		    {"./assets/sounds/clownmusic.ogg", 0 | rawrbox::SoundFlags::SOUND_3D}};

		rawrbox::RESOURCES::loadListAsync(initialContentFiles, [this]() {
			rawrbox::runOnRenderThread([this]() {
				this->contentLoaded();
			});
		});
	}

	void Game::contentLoaded() {
		if (this->_ready) return;

		// SETUP SOUNDS -------------------
		// SOUND -----
		// https://i.rawr.dev/Mystery%20Skulls%20-%20Freaking%20Out.mp3
		// https://i.rawr.dev/Just_a_Bit_Crazy.ogg
		this->_sound = rawrbox::BASS::loadHTTPSound("https://i.rawr.dev/Just_a_Bit_Crazy.ogg", rawrbox::SoundFlags::SOUND_3D | rawrbox::SoundFlags::BEAT_DETECTION | rawrbox::SoundFlags::BPM_DETECTION)->createInstance();
		this->_sound.lock()->setVolume(1.F);
		this->_sound.lock()->setLooping(true);
		this->_sound.lock()->set3D(10.F);
		this->_sound.lock()->setPosition({-3.F, 1.F, 0});
		this->_sound.lock()->setTempo(0.8F);
		this->_sound.lock()->play();

		this->_sound.lock()->onBEAT += [this](double) {
			this->_beat = 0.5F;
		};

		this->_sound.lock()->onBPM += [](float bpm) {
			fmt::print("BPM: {}\n", bpm);
		};

		this->_sound2 = rawrbox::BASS::loadSound("./assets/sounds/clownmusic.ogg")->createInstance();
		this->_sound2.lock()->setLooping(true);
		this->_sound2.lock()->set3D(10.F);
		this->_sound2.lock()->setPosition({3.F, 1.F, 0});
		this->_sound2.lock()->setTempo(1.2F);
		this->_sound2.lock()->play();
		// --------------------------------

		// SETUP MODELS -------------------
		{
			rawrbox::Mesh<> mesh = rawrbox::MeshUtils::generateGrid(24, {0.F, 0.F, 0.F});
			this->_modelGrid->addMesh(mesh);
			this->_modelGrid->upload();
		}
		// --------------------------------

		// Text test ----
		{
			this->_beatText->addText(*rawrbox::DEBUG_FONT_REGULAR, "BEAT", {-3.F, 1.3F, 0});
			this->_beatText->upload();
		}

		{
			this->_text->addText(*rawrbox::DEBUG_FONT_REGULAR, "HTTP LOADING", {-3.F, 1.1F, 0});
			this->_text->addText(*rawrbox::DEBUG_FONT_REGULAR, "LOCAL LOADING", {3.F, 1.1F, 0});
			this->_text->upload();
		}
		// ------

		this->_ready = true;
	}

	void Game::onThreadShutdown(rawrbox::ENGINE_THREADS thread) {
		if (thread == rawrbox::ENGINE_THREADS::THREAD_RENDER) {
			this->_beatText.reset();
			this->_modelGrid.reset();
			this->_text.reset();

			rawrbox::BASS::shutdown();
			rawrbox::RESOURCES::shutdown();
		}

		rawrbox::Window::shutdown(thread);
	}

	void Game::pollEvents() {
		rawrbox::Window::pollEvents();
	}

	void Game::update() {
		rawrbox::Window::update();

		rawrbox::CameraBase* cam = rawrbox::MAIN_CAMERA;
		rawrbox::BASS::setListenerLocation(cam->getPos(), cam->getForward(), cam->getUp());

		this->_beat = std::max(this->_beat - 0.05F, 0.F);
		this->_beatText->setPos({0, this->_beat, 0});
	}

	void Game::drawWorld() {
		if (!this->_ready) return;

		rawrbox::RENDERER->parallelRender(
		    this->_modelGrid,

		    this->_beatText,
		    this->_text);
	}

	void Game::drawOverlay() const {
		rawrbox::Stencil* stencil = rawrbox::RENDERER->stencil();
		stencil->drawText(fmt::format("FPS: {}", this->getCurrentFPS()), {static_cast<float>(stencil->getSize().x) - 15.F, 15.F}, rawrbox::Colors::White(), rawrbox::Colors::Black(), rawrbox::Alignment::Right);
	}

	void Game::draw() {
		rawrbox::Window::render(); // Commit primitives
	}
} // namespace bass_test