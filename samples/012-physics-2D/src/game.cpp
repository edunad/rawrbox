
#include <rawrbox/engine/static.hpp>
#include <rawrbox/physics_2d/manager.hpp>
#include <rawrbox/physics_2d/utils.hpp>
#include <rawrbox/render/cameras/orbit.hpp>
#include <rawrbox/render/models/utils/mesh.hpp>
#include <rawrbox/render/resources/texture.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/resources/manager.hpp>
#include <rawrbox/utils/keys.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <phys_2d_test/game.hpp>

namespace phys_2d_test {
	void Game::setupGLFW() {
#if defined(_DEBUG) && defined(RAWRBOX_SUPPORT_DX12)
		rawrbox::Window* window = rawrbox::Window::createWindow(Diligent::RENDER_DEVICE_TYPE_D3D12); // DX12 is faster on DEBUG than Vulkan, due to vulkan having extra check steps to prevent you from doing bad things
#else
		rawrbox::Window* window = rawrbox::Window::createWindow();
#endif
		window->setMonitor(-1);
		window->setTitle("2D PHYSICS TEST");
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
		cam->setAngle({0.F, 0.F, 0.F, 0.F});
		cam->canUseKeyboard([]() { return true; });
		cam->canUseMouse([]() { return true; });
		// --------------

		// Setup physics
		rawrbox::PHYSICS_2D::physSettings->apply_gravity = false;
		rawrbox::PHYSICS_2D::init();
		/*rawrbox::PHYSICS_2D::onContact += [](const muli::ContactManifold& contact) {
			fmt::print("[RawrBox-Physics2D] Body {} contacted with body {}\n", contact.contactPoints[0].id, contact.contactPoints[1].id);
		};*/
		// ----

		// Mount content
		rawrbox::VFS::mount("pak01_dir.vpk");
		// ----------

		// Add loaders
		rawrbox::RESOURCES::addLoader<rawrbox::TextureLoader>();
		// --------------

		// BINDS ----
		window->onKey += [this](rawrbox::Window& /*w*/, uint32_t key, uint32_t /*scancode*/, uint32_t action, uint32_t /*mods*/) {
			if (action != rawrbox::KEY_ACTION_UP || key != rawrbox::KEY_F1) return;
			this->_paused = !this->_paused;
			if (this->_timer != nullptr) this->_timer->pause(this->_paused);
		};
		// -----

		// Pre-compile shaders before content load
		render->precompile<rawrbox::MaterialUnlit>();
		// ---------------------------------------

		render->init();
	}

	void Game::loadContent() {
		std::vector<std::pair<std::string, uint32_t>> initialContentFiles = {
		    {"./assets/textures/crate_hl1.png", 64}};

		rawrbox::RESOURCES::loadListAsync(initialContentFiles, [this]() {
			rawrbox::runOnRenderThread([this]() {
				this->contentLoaded();
			});
		});
	}

	void Game::contentLoaded() {
		if (this->_ready) return;

		// Setup grid --
		{
			rawrbox::Mesh<> mesh = rawrbox::MeshUtils::generateGrid(12, {0.F, 0.F, 0.F});
			this->_modelGrid->addMesh(mesh);
		}

		this->_modelGrid->setPos({0, 5.F, 0.1F});
		this->_modelGrid->setEulerAngle({rawrbox::MathUtils::toRad(90), 0, 0});
		this->_modelGrid->upload();

		this->_texture = rawrbox::RESOURCES::getFile<rawrbox::ResourceTexture>("./assets/textures/crate_hl1.png")->get();

		// TIMER ---
		this->_timer = rawrbox::TIMER::create(
		    300, 25, [this]() { this->createBox({0, 5, 0}, {0.5F, 0.5F}); });
		this->_timer->pause(this->_paused);
		// --------

		this->_ready = true;
	}

	void Game::createBox(const rawrbox::Vector3f& pos, const rawrbox::Vector2f& size) {
		if (this->_texture == nullptr) return;

		std::unique_ptr<phys_2d_test::BoxOfDoom> box = std::make_unique<BoxOfDoom>();
		box->body = rawrbox::PHYSICS_2D::physWorld->CreateBox(size.x, size.y, muli::identity, muli::Body::Type::dynamic_body);
		box->body->SetFriction(0.2F);
		box->body->SetPosition(rawrbox::Phys2DUtils::vecToPos(pos.xy()));

		// Create model
		box->mdl = std::make_unique<rawrbox::Model<>>();

		rawrbox::Mesh<> mesh = rawrbox::MeshUtils::generatePlane({}, size);
		mesh.setTexture(this->_texture);

		box->mdl->addMesh(mesh);
		box->mdl->upload();

		// Store reference
		this->_boxes.push_back(std::move(box));
	}

	void Game::onThreadShutdown(rawrbox::ENGINE_THREADS thread) {
		if (thread == rawrbox::ENGINE_THREADS::THREAD_RENDER) {
			this->_modelGrid.reset();
			this->_boxes.clear();

			this->_texture = nullptr;
			this->_timer = nullptr;

			rawrbox::PHYSICS_2D::shutdown();
			rawrbox::RESOURCES::shutdown();
		}

		rawrbox::Window::shutdown(thread);
	}

	void Game::pollEvents() {
		rawrbox::Window::pollEvents();
	}

	void Game::update() {
		rawrbox::Window::update();
	}

	void Game::fixedUpdate() {
		if (this->_paused) return;
		rawrbox::PHYSICS_2D::tick();
	}

	void Game::drawWorld() {
		if (!this->_ready) return;
		if (this->_modelGrid != nullptr) this->_modelGrid->draw();

		// Draw boxes ----
		for (std::unique_ptr<phys_2d_test::BoxOfDoom>& b : this->_boxes) {
			muli::Body* body = b->body;
			if (body == nullptr) continue;

			rawrbox::Vector2f pos = rawrbox::Phys2DUtils::posToVec(body->GetPosition());

			b->mdl->setPos(pos);
			b->mdl->setEulerAngle({0, 0, body->GetAngle()});
			b->mdl->setColor(body->IsSleeping() ? rawrbox::Colors::Gray() : rawrbox::Colors::White());
		}

		rawrbox::RENDERER->parallelRender(static_cast<uint32_t>(this->_boxes.size()), [this](Diligent::IDeviceContext& /*context*/, uint32_t begin, uint32_t end) {
			for (uint32_t i = begin; i < end; i++) {
				const std::unique_ptr<phys_2d_test::BoxOfDoom>& b = this->_boxes[i];
				if (b->body != nullptr) b->mdl->draw();
			}
		});
		// ------------------
	}

	void Game::drawOverlay() const {
		rawrbox::Stencil* stencil = rawrbox::RENDERER->stencil();
		stencil->drawText(fmt::format("FPS: {}", this->getCurrentFPS()), {static_cast<float>(stencil->getSize().x) - 15.F, 15.F}, rawrbox::Colors::White(), rawrbox::Colors::Black(), rawrbox::Alignment::Right);

		if (!this->_ready) return;

		stencil->drawText(fmt::format("[F1]   PAUSED: {}", this->_paused), {15, 15});
	}

	void Game::draw() {
		rawrbox::Window::render(); // Commit primitives
	}
}; // namespace phys_2d_test