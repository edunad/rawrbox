#include <rawrbox/render/shadows/caster.hpp>
#include <rawrbox/render/shadows/manager.hpp>

#include <catch2/catch_test_macros.hpp>

namespace rawrbox {
	class TestCaster : public rawrbox::ShadowCaster {
	public:
		rawrbox::BBOX bounds = {{0.F, 0.F, 0.F}, {1.F, 1.F, 1.F}, {1.F, 1.F, 1.F}};
		uint64_t hash = 1;

		[[nodiscard]] bool canCastShadows() const override { return true; }
		[[nodiscard]] rawrbox::BBOX getShadowBounds() override { return this->bounds; }
		[[nodiscard]] uint64_t getShadowHash() const override { return this->hash; }
		void drawShadow(const rawrbox::ShadowDraw& /*draw*/) override {}
	};
} // namespace rawrbox

TEST_CASE("ShadowHash should behave as expected", "[rawrbox::ShadowHash]") {
	SECTION("rawrbox::ShadowHash::add") {
		rawrbox::ShadowHash a = {};
		rawrbox::ShadowHash b = {};
		REQUIRE(a.value == b.value);

		a.add(1U);
		a.add(2U);
		b.add(2U);
		b.add(1U);
		REQUIRE(a.value != b.value);
	}

	SECTION("rawrbox::ShadowHash::add matrix") {
		rawrbox::ShadowHash a = {};
		rawrbox::ShadowHash b = {};

		a.add(rawrbox::Matrix4x4{});
		b.add(rawrbox::Matrix4x4{});
		REQUIRE(a.value == b.value);

		rawrbox::Matrix4x4 moved = {};
		moved.translate({0.F, 0.F, 0.5F});

		b = {};
		b.add(moved);
		REQUIRE(a.value != b.value);
	}
}

TEST_CASE("SHADOWS should behave as expected", "[rawrbox::SHADOWS]") {
	rawrbox::SHADOWS::clearInvalid();

	SECTION("rawrbox::SHADOWS::update static") {
		rawrbox::TestCaster caster = {};
		caster.setShadowMode(rawrbox::ShadowMode::STATIC);

		rawrbox::SHADOWS::update();
		REQUIRE(rawrbox::SHADOWS::getInvalid().size() == 1);
		rawrbox::SHADOWS::clearInvalid();

		rawrbox::SHADOWS::update();
		REQUIRE(rawrbox::SHADOWS::getInvalid().empty());

		caster.bounds = {{1.F, 0.F, 0.F}, {2.F, 1.F, 1.F}, {1.F, 1.F, 1.F}};
		caster.hash = 2;
		rawrbox::SHADOWS::update();
		REQUIRE(rawrbox::SHADOWS::getInvalid().size() == 2);
		rawrbox::SHADOWS::clearInvalid();

		caster.hash = 3;
		rawrbox::SHADOWS::update();
		REQUIRE(rawrbox::SHADOWS::getInvalid().size() == 1);
		REQUIRE(rawrbox::SHADOWS::getInvalid().front() == caster.bounds);
		rawrbox::SHADOWS::clearInvalid();

		rawrbox::SHADOWS::update();
		REQUIRE(rawrbox::SHADOWS::getInvalid().empty());
	}

	SECTION("rawrbox::SHADOWS::update dynamic") {
		rawrbox::TestCaster caster = {};
		caster.setShadowMode(rawrbox::ShadowMode::DYNAMIC);

		rawrbox::SHADOWS::update();
		caster.hash = 2;
		rawrbox::SHADOWS::update();
		REQUIRE(rawrbox::SHADOWS::getInvalid().empty());
	}

	SECTION("rawrbox::SHADOWS::remove") {
		{
			rawrbox::TestCaster caster = {};
			caster.setShadowMode(rawrbox::ShadowMode::STATIC);

			rawrbox::SHADOWS::update();
			rawrbox::SHADOWS::clearInvalid();
		}

		REQUIRE(rawrbox::SHADOWS::getInvalid().size() == 1);
		REQUIRE(rawrbox::SHADOWS::getCasters().empty());
	}

	rawrbox::SHADOWS::clearInvalid();
}
