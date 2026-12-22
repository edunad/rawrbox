
#include <rawrbox/render/cameras/orbit.hpp>
#include <rawrbox/render/models/utils/mesh.hpp>
#include <rawrbox/render/plugins/particle_engine.hpp>
#include <rawrbox/render/resources/texture.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/resources/manager.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <particle_system/game.hpp>

#include <fmt/format.h>

namespace particle_system {
	void Game::setupGLFW() {
#if defined(_DEBUG) && defined(RAWRBOX_SUPPORT_DX12)
		rawrbox::Window* window = rawrbox::Window::createWindow(Diligent::RENDER_DEVICE_TYPE_D3D12); // DX12 is faster on DEBUG than Vulkan, due to vulkan having extra check steps to prevent you from doing bad things
#else
		rawrbox::Window* window = rawrbox::Window::createWindow();
#endif
		window->setMonitor(-1);
		window->setTitle("PARTICLE TEST");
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
		render->addPlugin<rawrbox::ParticleEnginePlugin>();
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
		rawrbox::RESOURCES::addLoader<rawrbox::TextureLoader>();
		// --------------

		// BINDS ----
		window->onKey += [this](rawrbox::Window& /*w*/, uint32_t key, uint32_t /*scancode*/, uint32_t action, uint32_t /*mods*/) {
			if (!this->_ready || action != rawrbox::KEY_ACTION_UP) return;
			if (key != rawrbox::KEY_F1) return;

			this->_paused = !this->_paused;

			if (this->_emitter) this->_emitter->setPaused(this->_paused);
			if (this->_emitter2) this->_emitter2->setPaused(this->_paused);
		};
		// -----

		// Pre-compile shaders before content load
		render->precompile<rawrbox::MaterialParticle, rawrbox::MaterialUnlit, rawrbox::MaterialText3D>();
		// ---------------------------------------

		render->init();
	}

	void Game::loadContent() {
		std::vector<std::pair<std::string, uint32_t>> initialContentFiles = {
		    {"./assets/textures/particles.png", 32},
		};

		rawrbox::RESOURCES::loadListAsync(initialContentFiles, [this]() {
			rawrbox::runOnRenderThread([this]() {
				this->contentLoaded();
			});
		});
	}

	void Game::contentLoaded() {
		if (this->_ready) return;

		// Setup model --
		const rawrbox::Mesh<> mesh = rawrbox::MeshUtils::generateGrid(12, {0.F, 0.F, 0.F});

		this->_model->addMesh(mesh);
		this->_model->upload();
		// --------------

		// Text test ----
		this->_text->addText(*rawrbox::DEBUG_FONT_REGULAR, "EMITTER", {0, 2.3F, 0});
		this->_text->upload();
		// ------

		rawrbox::TextureBase* texture = rawrbox::RESOURCES::getFile<rawrbox::ResourceTexture>("./assets/textures/particles.png")->get();

		// Setup emitter ---
		{
			this->_emitter->setTexture(texture);
			this->_emitter->setAtlasIndex(0, 2);

			this->_emitter->setPos({2, 0.1F, 0});
			this->_emitter->setVelocity(rawrbox::Vector3f{-0.5F, 0.F, -0.5F}, rawrbox::Vector3f{0.5F, 0.8F, 0.5F});

			this->_emitter->setColorTransition({rawrbox::Colors::Orange(),
			    rawrbox::Colors::Red(),
			    rawrbox::Colors::Purple(),
			    rawrbox::Colorf{1.0F, 1.0F, 1.0F, 0.0F}});

			this->_emitter->setLifetimeRange(0.5F, 1.0F);
			this->_emitter->setSpawnRate(100.F);
			this->_emitter->setSize(rawrbox::Vector4f{0.2F, 0.2F, 0.2F, 0.2F});

			this->_emitter->setRotation(rawrbox::Vector3f{0.0F, 0.0F, 0.0F}, rawrbox::Vector3f{0.0F, 5.0F, 6.28F});
			this->_emitter->setGravityMul(-0.5F);

			this->_emitter->upload();
		}

		{
			this->_emitter2->setTexture(texture);
			this->_emitter2->setAtlasIndex(6, 8);

			this->_emitter2->setPos({0, 2.F, 0});
			this->_emitter2->setVelocity(rawrbox::Vector3f{-0.5F, 0.F, -0.5F}, rawrbox::Vector3f{0.5F, 0.8F, 0.5F});

			this->_emitter2->setColorTransition({rawrbox::Colorf{1.0F, 1.0F, 0.0F, 1.0F},
			    rawrbox::Colorf{1.0F, 0.5F, 0.0F, 1.0F},
			    rawrbox::Colorf{1.0F, 0.0F, 0.0F, 1.0F},
			    rawrbox::Colorf{0.5F, 0.0F, 0.0F, 0.0F}});

			this->_emitter2->setLifetimeRange(0.5F, 1.0F);
			this->_emitter2->setSpawnRate(5.F);
			this->_emitter2->setSize(rawrbox::Vector4f{0.2F, 0.2F, 0.2F, 0.2F});
			this->_emitter2->billboard(rawrbox::MeshBilldboard::ALL);

			// this->_emitter2->setRotation(rawrbox::Vector3f{0.0F, 0.0F, 0.0F}, rawrbox::Vector3f{0.0F, 4.0F, 6.28F});
			this->_emitter2->setGravityMul(1.0F);

			this->_emitter2->upload();
		}
		// -----------------

		this->_ready = true;
	}

	void Game::onThreadShutdown(rawrbox::ENGINE_THREADS thread) {
		if (thread == rawrbox::ENGINE_THREADS::THREAD_RENDER) {
			this->_emitter.reset();
			this->_emitter2.reset();
			this->_model.reset();
			this->_text.reset();
		}

		rawrbox::Window::shutdown(thread);
	}

	void Game::pollEvents() {
		rawrbox::Window::pollEvents();
	}

	void Game::update() {
		rawrbox::Window::update();
		if (!this->_ready) return;

		const float f = static_cast<float>(rawrbox::FRAME);
		if (this->_emitter != nullptr) this->_emitter->setPos(rawrbox::Vector3f(std::cos(f) * 2.F, 0, std::sin(f) * 2.F));
	}

	void Game::drawWorld() {
		if (!this->_ready) return;

		rawrbox::RENDERER->parallelRender(
		    this->_model,
		    this->_text,

		    this->_emitter,
		    this->_emitter2);
	}

	void Game::drawOverlay() const {
		rawrbox::Stencil* stencil = rawrbox::RENDERER->stencil();
		if (stencil == nullptr) return;

		stencil->drawText(fmt::format("[F1] PAUSED: {}", this->_paused), {static_cast<float>(stencil->getSize().x) - 15.F, 15.F}, rawrbox::Colors::White(), rawrbox::Colors::Black(), rawrbox::Alignment::Right);
		stencil->drawText(fmt::format("FPS: {}", this->getCurrentFPS()), {static_cast<float>(stencil->getSize().x) - 15.F, 25.F}, rawrbox::Colors::White(), rawrbox::Colors::Black(), rawrbox::Alignment::Right);
	}

	void Game::draw() {
		rawrbox::Window::render(); // Commit primitives
	}
} // namespace particle_system