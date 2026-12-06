#pragma once

#include <rawrbox/engine/engine.hpp>
#include <rawrbox/render/models/model.hpp>
#include <rawrbox/render/models/text3D.hpp>
#include <rawrbox/render/particles/emitter.hpp>

#include <memory>

namespace particle_system {
	class Game : public rawrbox::Engine {
		std::unique_ptr<rawrbox::Model<>> _model = std::make_unique<rawrbox::Model<>>();
		std::unique_ptr<rawrbox::Text3D<>> _text = std::make_unique<rawrbox::Text3D<>>();

		std::unique_ptr<rawrbox::Emitter<>> _emitter = std::make_unique<rawrbox::Emitter<>>(100);
		std::unique_ptr<rawrbox::Emitter<>> _emitter2 = std::make_unique<rawrbox::Emitter<>>(100);

		bool _ready = false;
		bool _paused = false;

		void setupGLFW() override;
		void init() override;
		void onThreadShutdown(rawrbox::ENGINE_THREADS thread) override;
		void pollEvents() override;
		void update() override;

		void draw() override;

	public:
		Game() = default;
		Game(const Game&) = delete;
		Game(Game&&) = delete;
		Game& operator=(const Game&) = delete;
		Game& operator=(Game&&) = delete;
		~Game() override = default;

		void drawWorld();
		void drawOverlay() const;

		void loadContent();
		void contentLoaded();
	};
} // namespace particle_system