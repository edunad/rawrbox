#include <rawrbox/math/vector2.hpp>
#include <rawrbox/math/vector3.hpp>
#include <rawrbox/math/vector4.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

TEST_CASE("Vector4 should behave as expected", "[rawrbox::Vector4]") {
	rawrbox::Vector4 q = rawrbox::Vector4{3.F, 1.F, 7.F, 10.F};

	SECTION("rawrbox::Vector4") {
		REQUIRE(q.x == 3.F);
		REQUIRE(q.y == 1.F);
		REQUIRE(q.z == 7.F);
		REQUIRE(q.w == 10.F);
	}

	SECTION("rawrbox::Vector3 to rawrbox::Vector4") {
		rawrbox::Vector4 q2 = rawrbox::Vector4{rawrbox::Vector3{3, 1, 7}, 10.F};
		REQUIRE(q2.x == 3.F);
		REQUIRE(q2.y == 1.F);
		REQUIRE(q2.z == 7.F);
		REQUIRE(q2.w == 10.F);
	}

	SECTION("rawrbox::Vector2 to rawrbox::Vector4") {
		rawrbox::Vector4 q2 = rawrbox::Vector4{rawrbox::Vector2{3, 1}, 7.F, 10.F};
		REQUIRE(q2.x == 3.F);
		REQUIRE(q2.y == 1.F);
		REQUIRE(q2.z == 7.F);
		REQUIRE(q2.w == 10.F);
	}

	SECTION("rawrbox::Vector4::length") {
		REQUIRE(q.length() == 12.60952F);
	}

	SECTION("rawrbox::Vector4::normalized") {
		rawrbox::Vector4f n = q.normalized();

		REQUIRE_THAT(n.x, Catch::Matchers::WithinAbs(0.23792F, 0.0001F));
		REQUIRE_THAT(n.y, Catch::Matchers::WithinAbs(0.07931F, 0.0001F));
		REQUIRE_THAT(n.z, Catch::Matchers::WithinAbs(0.55514F, 0.0001F));
		REQUIRE_THAT(n.w, Catch::Matchers::WithinAbs(0.79305F, 0.0001F));
	}

	SECTION("rawrbox::Vector4::normalized zero length") {
		rawrbox::Vector4f n = rawrbox::Vector4f::zero().normalized();

		REQUIRE_FALSE(n.isNAN());
		REQUIRE(n == rawrbox::Vector4f::zero());
	}

	SECTION("rawrbox::Vector4::lerp") {
		rawrbox::Vector4f o = rawrbox::Vector4f{1.F, 1.F, 0.F, 10.F};
		rawrbox::Vector4f n = q.lerp(o, 0.5F);

		REQUIRE_THAT(n.x, Catch::Matchers::WithinAbs(2.0F, 0.0001F));
		REQUIRE_THAT(n.y, Catch::Matchers::WithinAbs(1.0F, 0.0001F));
		REQUIRE_THAT(n.z, Catch::Matchers::WithinAbs(3.5F, 0.0001F));
		REQUIRE_THAT(n.w, Catch::Matchers::WithinAbs(10.F, 0.0001F));
	}

	SECTION("rawrbox::Vector4::slerp") {
		rawrbox::Vector4f start = rawrbox::Vector4f{1.F, 0.F, 0.F, 0.F};
		rawrbox::Vector4f end = rawrbox::Vector4f{0.F, 1.F, 0.F, 0.F};
		rawrbox::Vector4f n = start.slerp(end, 0.5F);

		REQUIRE_THAT(n.x, Catch::Matchers::WithinAbs(0.5F, 0.0001F));
		REQUIRE_THAT(n.y, Catch::Matchers::WithinAbs(0.5F, 0.0001F));
		REQUIRE_THAT(n.z, Catch::Matchers::WithinAbs(0.F, 0.0001F));
		REQUIRE_THAT(n.w, Catch::Matchers::WithinAbs(0.F, 0.0001F));
	}

	SECTION("rawrbox::Vector4::toEuler") {
		rawrbox::Vector3f n = q.toEuler();

		REQUIRE_THAT(n.x, Catch::Matchers::WithinAbs(1.82212F, 0.0001F));
		REQUIRE_THAT(n.y, Catch::Matchers::WithinAbs(-1.5708F, 0.0001F));
		REQUIRE_THAT(n.z, Catch::Matchers::WithinAbs(2.16666F, 0.0001F));
	}

	SECTION("rawrbox::Vector4::min and max") {
		rawrbox::Vector4f a = rawrbox::Vector4f{3.F, 1.F, 7.F, 10.F};
		rawrbox::Vector4f b = rawrbox::Vector4f{1.F, 4.F, 0.F, 2.F};

		rawrbox::Vector4f mx = a.max(b);
		REQUIRE(mx.x == 3.F);
		REQUIRE(mx.y == 4.F);
		REQUIRE(mx.z == 7.F);
		REQUIRE(mx.w == 10.F);

		rawrbox::Vector4f mn = a.min(b);
		REQUIRE(mn.x == 1.F);
		REQUIRE(mn.y == 1.F);
		REQUIRE(mn.z == 0.F);
		REQUIRE(mn.w == 2.F);
	}

	SECTION("rawrbox::Vector4::operator*=") {
		rawrbox::Vector4f a = rawrbox::Vector4f{3.F, 1.F, 7.F, 10.F};
		rawrbox::Vector4f b = rawrbox::Vector4f{1.F, 1.F, 0.F, 10.F};
		rawrbox::Vector4f expected = a * b;

		rawrbox::Vector4f& ref = (a *= b);
		REQUIRE(&ref == &a);
		REQUIRE(a == expected);
		REQUIRE(a.x == 33.F);
		REQUIRE(a.y == 27.F);
		REQUIRE(a.z == 72.F);
		REQUIRE(a.w == 96.F);
	}

	SECTION("rawrbox::Vector4::toQuat") {
		rawrbox::Vector4f n2 = rawrbox::Vector4f::toQuat({0.4F, 0.12F, 0.8F});

		REQUIRE_THAT(n2.x, Catch::Matchers::WithinAbs(0.15977F, 0.0001F));
		REQUIRE_THAT(n2.y, Catch::Matchers::WithinAbs(-0.13136F, 0.0001F));
		REQUIRE_THAT(n2.z, Catch::Matchers::WithinAbs(0.39194F, 0.0001F));
		REQUIRE_THAT(n2.w, Catch::Matchers::WithinAbs(0.89644F, 0.0001F));
	}
}
