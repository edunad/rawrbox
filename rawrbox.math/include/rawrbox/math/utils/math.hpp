#pragma once

#include <rawrbox/math/matrix4x4.hpp>
#include <rawrbox/math/pi.hpp>

#include <cmath>
#include <vector>

namespace rawrbox {

	class MathUtils {
	public:
		template <typename T = int>
			requires(std::is_integral_v<T> || std::is_floating_point_v<T>)
		static inline T repeat(T val, T min, T max) {
			T range = max - min;
			T offset = val - min;

			if constexpr (std::is_floating_point_v<T>) {
				offset = std::fmod(offset, range);
			} else {
				offset = static_cast<T>(offset % range);
			}

			if (offset < 0) offset += range;
			if (offset >= range) offset -= range;

			return offset + min;
		}

		template <typename T = int>
			requires(std::is_integral_v<T> || std::is_floating_point_v<T>)
		static inline T pingPong(T val, T max) {
			return static_cast<T>(val - (std::floor(val / max) * max));
		}

		static float toRad(float val);
		static float toDeg(float val);

		static float round(float val, int precision = 2);

		template <typename T = float>
			requires(std::is_integral_v<T> || std::is_floating_point_v<T>)
		static T divideRound(T nominator, T denominator) {
			return (nominator + denominator - static_cast<T>(1)) / denominator;
		}

		static float lerp(float a, float b, float lerpFactor);

		static void hermite(const float* p0, const float* m0, const float* p1, const float* m1, float t, float interval, float* out, size_t count);

		static float sample(const std::vector<float>& samples, float t);

		// https://gist.github.com/itsmrpeck/be41d72e9d4c72d2236de687f6f53974
		static float angleLerp(float a, float b, float lerpFactor);

		static float angleRadLerp(float a, float b, float lerpFactor);

		template <typename T = int>
			requires(std::is_integral_v<T>)
		static T nextPow2(T val) {
			if (val <= 0) return 1;
			if (val & (val - 1)) {
				val--;

				for (T i = 1; i < sizeof(T) * 8; i <<= 1) {
					val |= val >> i;
				}

				val++;
			}

			return val;
		}

		// In DEG
		static float angleDistance(float A, float B);

		// VEC
		static rawrbox::Vector3f applyRotation(const rawrbox::Vector3f& vert, const rawrbox::Vector4f& ang);

		static rawrbox::Vector2f toRad(const rawrbox::Vector2f& vec);
		static rawrbox::Vector2f toDeg(const rawrbox::Vector2f& vec);

		static rawrbox::Vector3f toRad(const rawrbox::Vector3f& vec);
		static rawrbox::Vector3f toDeg(const rawrbox::Vector3f& vec);
	};
} // namespace rawrbox
