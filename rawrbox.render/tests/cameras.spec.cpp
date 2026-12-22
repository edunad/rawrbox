#include <rawrbox/render/cameras/ortho.hpp>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Camera should behave as expected", "[rawrbox::Camera]") {
	rawrbox::CameraOrtho camera({64U, 64U});

	SECTION("rawrbox::CameraBase::shouldRenderLayer") {
		REQUIRE_FALSE(camera.shouldRenderLayer(1U));

		camera.setLayers(1U);
		REQUIRE(camera.shouldRenderLayer(1U));
		REQUIRE_FALSE(camera.shouldRenderLayer(2U));

		camera.setLayers(rawrbox::CameraLayers::LAYER_1 | rawrbox::CameraLayers::LAYER_2);
		REQUIRE(camera.shouldRenderLayer(rawrbox::CameraLayers::LAYER_1));
		REQUIRE(camera.shouldRenderLayer(rawrbox::CameraLayers::LAYER_2));
		REQUIRE_FALSE(camera.shouldRenderLayer(1U));
	}
}
