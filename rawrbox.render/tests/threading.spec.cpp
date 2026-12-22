#include <rawrbox/render/threading/render_thread_pool.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

namespace rawrbox {
	class TestRenderThreadPool : public rawrbox::RenderThreadPool {
	public:
		using rawrbox::RenderThreadPool::split;
	};
} // namespace rawrbox

TEST_CASE("RenderThreadPool should behave as expected", "[rawrbox::RenderThreadPool]") {
	std::vector<uint32_t> bounds = {};

	SECTION("rawrbox::RenderThreadPool::split without weights") {
		REQUIRE(rawrbox::TestRenderThreadPool::split(bounds, 10, 4, {}) == 4);
		REQUIRE(bounds == std::vector<uint32_t>{0, 2, 5, 7, 10});

		REQUIRE(rawrbox::TestRenderThreadPool::split(bounds, 3, 3, {}) == 3);
		REQUIRE(bounds == std::vector<uint32_t>{0, 1, 2, 3});
	}

	SECTION("rawrbox::RenderThreadPool::split with weights") {
		const std::vector<uint32_t> weights = {1, 1, 1, 9, 1, 1};

		REQUIRE(rawrbox::TestRenderThreadPool::split(bounds, 6, 3, weights) == 3);
		REQUIRE(bounds == std::vector<uint32_t>{0, 3, 4, 6});
	}

	SECTION("rawrbox::RenderThreadPool::split only counts the parts with work") {
		const std::vector<uint32_t> weights = {8, 1, 1, 1};

		REQUIRE(rawrbox::TestRenderThreadPool::split(bounds, 4, 4, weights) == 2);
		REQUIRE(bounds == std::vector<uint32_t>{0, 1, 4, 4, 4});

		const std::vector<uint32_t> single = {5, 0, 0};
		REQUIRE(rawrbox::TestRenderThreadPool::split(bounds, 3, 3, single) == 1);
		REQUIRE(bounds == std::vector<uint32_t>{0, 3, 3, 3});
	}

	SECTION("rawrbox::RenderThreadPool state outside of a job") {
		REQUIRE_FALSE(rawrbox::RenderThreadPool::isRecording());
		REQUIRE(rawrbox::RenderThreadPool::currentContext() == nullptr);
		REQUIRE(rawrbox::RenderThreadPool::contextIndex() == 0);
	}
}
