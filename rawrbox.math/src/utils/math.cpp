
#include <rawrbox/math/utils/math.hpp>

namespace rawrbox {
	float MathUtils::toRad(float val) {
		return val * rawrbox::pi<float> / 180.F;
	}

	float MathUtils::toDeg(float val) {
		return val * 180.F / rawrbox::pi<float>;
	}

	float MathUtils::round(float val, int precision) {
		if (precision == 0) return std::roundf(val);

		const float scale = std::pow(10.F, static_cast<float>(precision));
		return std::roundf(val * scale) / scale;
	}

	float MathUtils::lerp(float a, float b, float lerpFactor) {
		return ((1.F - lerpFactor) * a) + (lerpFactor * b);
	}

	void MathUtils::hermite(const float* p0, const float* m0, const float* p1, const float* m1, float t, float interval, float* out, size_t count) {
		const float t2 = t * t;
		const float t3 = t2 * t;

		const float h00 = 2.F * t3 - 3.F * t2 + 1.F;
		const float h10 = t3 - 2.F * t2 + t;
		const float h01 = -2.F * t3 + 3.F * t2;
		const float h11 = t3 - t2;

		for (size_t i = 0; i < count; i++) {
			out[i] = h00 * p0[i] + h10 * interval * m0[i] + h01 * p1[i] + h11 * interval * m1[i];
		}
	}

	float MathUtils::sample(const std::vector<float>& samples, float t) {
		int count = static_cast<int>(samples.size());
		if (count == 0) return 0;
		if (count == 1) return samples[0];

		float f = t * (count - 1);
		int idLower = static_cast<int>(std::floor(f));
		int idUpper = static_cast<int>(std::floor(f + 1));

		if (idUpper >= count) return samples[count - 1];
		if (idLower < 0) return samples[0];

		return std::lerp(samples[idLower], samples[idUpper], f - idLower);
	}

	float MathUtils::angleLerp(float a, float b, float lerpFactor) {
		float result = 0.F;
		float diff = b - a;

		if (diff < -180.F) {
			// lerp upwards past 360
			b += 360.F;
			result = MathUtils::lerp(a, b, lerpFactor);
			if (result >= 360.F) result -= 360.F;
		} else if (diff > 180.F) {
			// lerp downwards past 0
			b -= 360.F;
			result = MathUtils::lerp(a, b, lerpFactor);
			if (result < 0.F) result += 360.F;
		} else {
			// straight lerp
			result = MathUtils::lerp(a, b, lerpFactor);
		}

		return result;
	}

	float MathUtils::angleRadLerp(float a, float b, float lerpFactor) {
		if (a == b) return b;

		float PI = rawrbox::pi<float>;
		float PI_TIMES_TWO = PI * 2;

		float result = 0.F;
		float diff = b - a;

		if (diff < -PI) {
			// lerp upwards past PI_TIMES_TWO
			b += PI_TIMES_TWO;
			result = MathUtils::lerp(a, b, lerpFactor);
			if (result >= PI_TIMES_TWO) result -= PI_TIMES_TWO;

		} else if (diff > PI) {
			// lerp downwards past 0
			b -= PI_TIMES_TWO;
			result = MathUtils::lerp(a, b, lerpFactor);
			if (result < 0.F) result += PI_TIMES_TWO;
		} else {
			// straight lerp
			result = MathUtils::lerp(a, b, lerpFactor);
		}

		return result;
	}

	// In DEG
	float MathUtils::angleDistance(float A, float B) {
		if (A >= 180) A = -180.F + std::fmod(A + 180, 360.F);
		if (A <= -180) A = 180.F + std::fmod(A + 180, -360.F);
		if (B >= 180) B = -180.F + std::fmod(B + 180, 360.F);
		if (B <= -180) B = 180.F + std::fmod(B + 180, -360.F);

		float diff = std::abs(A - B);
		return std::min(diff, 360.F - diff);
	}

	// VEC
	rawrbox::Vector3f MathUtils::applyRotation(const rawrbox::Vector3f& vert, const rawrbox::Vector4f& ang) {
		rawrbox::Matrix4x4 translationMatrix = {};
		translationMatrix.translate({-ang.x, -ang.y, ang.z});

		rawrbox::Matrix4x4 rotationMatrix = {};
		rotationMatrix.rotateXYZ(ang.xyz());

		rawrbox::Matrix4x4 reverseTranslationMatrix = {};
		reverseTranslationMatrix.translate({ang.x, ang.y, ang.z});

		rawrbox::Matrix4x4 mul = translationMatrix * rotationMatrix * reverseTranslationMatrix;

		rawrbox::Vector4f v = {vert.x, vert.y, vert.z, -1.0F};
		rawrbox::Vector4f res = mul.mulVec(v);

		rawrbox::Vector3f out;
		out.x = res.x;
		out.y = res.y;
		out.z = res.z;

		return out;
	}

	rawrbox::Vector2f MathUtils::toRad(const rawrbox::Vector2f& vec) {
		return {MathUtils::toRad(vec.x), MathUtils::toRad(vec.y)};
	}

	rawrbox::Vector2f MathUtils::toDeg(const rawrbox::Vector2f& vec) {
		return {MathUtils::toDeg(vec.x), MathUtils::toDeg(vec.y)};
	}

	rawrbox::Vector3f MathUtils::toRad(const rawrbox::Vector3f& vec) {
		return {MathUtils::toRad(vec.x), MathUtils::toRad(vec.y), MathUtils::toRad(vec.z)};
	}

	rawrbox::Vector3f MathUtils::toDeg(const rawrbox::Vector3f& vec) {
		return {MathUtils::toDeg(vec.x), MathUtils::toDeg(vec.y), MathUtils::toDeg(vec.z)};
	}
} // namespace rawrbox