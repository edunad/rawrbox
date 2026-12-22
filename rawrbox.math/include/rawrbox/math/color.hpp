#pragma once

#include <rawrbox/math/vector3.hpp>

#include <array>
#include <cstdint>

namespace rawrbox {
	template <class NumberType>
		requires(std::is_integral_v<NumberType> || std::is_floating_point_v<NumberType>)
	class Color_t {
	private:
		using ColorType = Color_t<NumberType>;

	public:
		NumberType r = 0, g = 0, b = 0, a = 1;

		Color_t() = default;
		constexpr Color_t(NumberType _r, NumberType _g, NumberType _b, NumberType _a = 1) : r(_r), g(_g), b(_b), a(_a) {}
		constexpr Color_t(const std::array<NumberType, 4>& arr) : r(arr[0]), g(arr[1]), b(arr[2]), a(arr[3]) {}

		constexpr static Color_t<NumberType> RGBAHex(uint32_t x) {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return {
				    ((x >> 24) & 0xFF) / 255.0F,
				    ((x >> 16) & 0xFF) / 255.0F,
				    ((x >> 8) & 0xFF) / 255.0F,
				    ((x)&0xFF) / 255.0F};
			} else {
				return {
				    static_cast<NumberType>(((x >> 24) & 0xFF)),
				    static_cast<NumberType>(((x >> 16) & 0xFF)),
				    static_cast<NumberType>(((x >> 8) & 0xFF)),
				    static_cast<NumberType>(((x)&0xFF))};
			}
		}

		constexpr static Color_t<NumberType> RGBHex(uint32_t x) {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return {
				    ((x >> 16) & 0xFF) / 255.0F,
				    ((x >> 8) & 0xFF) / 255.0F,
				    ((x)&0xFF) / 255.0F,
				    1.F};
			} else {
				return {
				    static_cast<NumberType>(((x >> 16) & 0xFF)),
				    static_cast<NumberType>(((x >> 8) & 0xFF)),
				    static_cast<NumberType>(((x)&0xFF)),
				    255};
			}
		}

		[[nodiscard]] NumberType GammaToLinear(const NumberType& x) const {
			float val = static_cast<float>(x);
			return val <= 0.04045F ? static_cast<NumberType>(val / 12.92F) : static_cast<NumberType>(std::pow((val + 0.055F) / 1.055F, 2.4F));
		}

		[[nodiscard]] NumberType LinearToGamma(const NumberType& x) const {
			float val = static_cast<float>(x);
			return val <= 0.0031308 ? static_cast<NumberType>(val * 12.92F) : static_cast<NumberType>(1.055F * std::pow(val, 1.F / 2.4F) - 0.055F);
		}

		[[nodiscard]] Color_t<NumberType> toLinear() const {
			return {this->GammaToLinear(this->r), this->GammaToLinear(this->g), this->GammaToLinear(this->b), this->a};
		}

		[[nodiscard]] Color_t<NumberType> toSRGB() const {
			return {this->LinearToGamma(this->r), this->LinearToGamma(this->g), this->LinearToGamma(this->b), this->a};
		}

		[[nodiscard]] std::string toHEX() const {
			std::array<char, 10> hexColor = {};

			if constexpr (std::is_floating_point_v<NumberType>) {
				rawrbox::Color_t<int> cast = this->cast<int>();
				std::snprintf(hexColor.data(), sizeof(hexColor), "#%02x%02x%02x%02x", cast.r, cast.g, cast.b, cast.a);
			} else {
				std::snprintf(hexColor.data(), sizeof(hexColor), "#%02x%02x%02x%02x", static_cast<int>(this->r), static_cast<int>(this->g), static_cast<int>(this->b), static_cast<int>(this->a));
			}

			return std::string(hexColor.data());
		}

		template <class ReturnType>
			requires(!std::is_same_v<NumberType, ReturnType>)
		[[nodiscard]] Color_t<ReturnType> cast() const {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return Color_t<ReturnType>(
				    static_cast<ReturnType>(this->r * 255.0F),
				    static_cast<ReturnType>(this->g * 255.0F),
				    static_cast<ReturnType>(this->b * 255.0F),
				    static_cast<ReturnType>(this->a * 255.0F));
			} else {
				return Color_t<ReturnType>(
				    static_cast<ReturnType>(this->r) / 255.0F,
				    static_cast<ReturnType>(this->g) / 255.0F,
				    static_cast<ReturnType>(this->b) / 255.0F,
				    static_cast<ReturnType>(this->a) / 255.0F);
			}
		}

		constexpr static ColorType debug(int index) {
			std::array cols{
			    ColorType(255, 82, 82, 255),   // rgb(255, 82, 82)
			    ColorType(51, 217, 178, 255),  // rgb(51, 217, 178)
			    ColorType(52, 172, 224, 255),  // rgb(52, 172, 224)
			    ColorType(112, 111, 211, 255), // rgb(112, 111, 211)
			    ColorType(212, 24, 108, 255),  // rgb(212, 24, 108)
			    ColorType(255, 0, 255, 255),   // rgb(252, 0, 255)
			    ColorType(241, 196, 15, 255),  // rgb(241, 196, 15)
			    ColorType(88, 177, 159, 255),  // rgb(88, 177, 159)
			    ColorType(27, 20, 100, 255),   // rgb(27, 20, 100)
			    ColorType(87, 88, 187, 255),   // rgb(87, 88, 187)
			    ColorType(255, 255, 255, 255)  // rgb(255, 255, 255)
			};

			ColorType col = cols[index % cols.size()];
			if constexpr (std::is_floating_point_v<NumberType>) {
				return col / 255.0F;
			} else {
				return col;
			}
		}

		[[nodiscard]] ColorType lerp(const ColorType& other, float timestep) const {
			if ((*this) == other) return other;
			ColorType ret;

			ret.r = static_cast<NumberType>(static_cast<float>(this->r) + static_cast<float>(other.r - this->r) * timestep);
			ret.g = static_cast<NumberType>(static_cast<float>(this->g) + static_cast<float>(other.g - this->g) * timestep);
			ret.b = static_cast<NumberType>(static_cast<float>(this->b) + static_cast<float>(other.b - this->b) * timestep);
			ret.a = static_cast<NumberType>(static_cast<float>(this->a) + static_cast<float>(other.a - this->a) * timestep);

			return ret;
		}

		[[nodiscard]] ColorType strength(float strength) const {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return {this->r * strength, this->g * strength, this->b * strength, 1.F};
			} else {
				return {static_cast<NumberType>(this->r * strength), static_cast<NumberType>(this->g * strength), static_cast<NumberType>(this->b * strength), 255};
			}
		}

		[[nodiscard]] std::array<NumberType, 4> data() const {
			return {this->r, this->g, this->b, this->a};
		}

		[[nodiscard]] rawrbox::Vector3_t<NumberType> rgb() const {
			return {this->r, this->g, this->b};
		}

		[[nodiscard]] rawrbox::Vector3_t<NumberType> bgr() const {
			return {this->b, this->g, this->r};
		}

		[[nodiscard]] ColorType bgra() const {
			return {this->b, this->g, this->r, this->a};
		}

		[[nodiscard]] NumberType max() const {
			return std::max(std::max(this->r, this->g), this->b);
		}

		[[nodiscard]] bool invisible() const { return this->a == 0; }
		[[nodiscard]] bool hasTransparency() const {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return this->a != 1.F;
			} else {
				return this->a != 255;
			}
		}

		[[nodiscard]] NumberType dot(const ColorType& other) const {
			return this->r * other.r + this->g * other.g + this->b * other.b + this->a * other.a;
		}

		[[nodiscard]] uint32_t pack() const {
			return rawrbox::PackUtils::packRgba8(static_cast<float>(this->r), static_cast<float>(this->g), static_cast<float>(this->b), static_cast<float>(this->a));
		}

		ColorType operator-(const ColorType& other) const {
			return ColorType(this->r - other.r, this->g - other.g, this->b - other.b, this->a - other.a);
		}

		ColorType operator+(const ColorType& other) const {
			return ColorType(this->r + other.r, this->g + other.g, this->b + other.b, this->a + other.a);
		}

		ColorType operator*(const ColorType& other) const {
			return ColorType(this->r * other.r, this->g * other.g, this->b * other.b, this->a * other.a);
		}

		ColorType operator/(const ColorType& other) const {
			return ColorType(this->r / other.r, this->g / other.g, this->b / other.b, this->a / other.a);
		}

		ColorType operator-(NumberType other) const {
			return ColorType(this->r - other, this->g - other, this->b - other, this->a - other);
		}

		ColorType operator+(NumberType other) const {
			return ColorType(this->r + other, this->g + other, this->b + other, this->a + other);
		}

		ColorType operator*(NumberType scale) const {
			return ColorType(this->r * scale, this->g * scale, this->b * scale, this->a * scale);
		}

		ColorType operator/(NumberType scale) const {
			return ColorType(this->r / scale, this->g / scale, this->b / scale, this->a / scale);
		}

		ColorType& operator-=(const ColorType& other) {
			this->r -= other.r;
			this->g -= other.g;
			this->b -= other.b;
			this->a -= other.a;
			return *this;
		}

		ColorType& operator+=(const ColorType& other) {
			this->r += other.r;
			this->g += other.g;
			this->b += other.b;
			this->a += other.a;
			return *this;
		}

		ColorType& operator*=(const ColorType& other) {
			this->r *= other.r;
			this->g *= other.g;
			this->b *= other.b;
			this->a *= other.a;
			return *this;
		}

		ColorType& operator/=(const ColorType& other) {
			this->r /= other.r;
			this->g /= other.g;
			this->b /= other.b;
			this->a /= other.a;
			return *this;
		}

		ColorType& operator-=(NumberType other) {
			this->r -= other;
			this->g -= other;
			this->b -= other;
			this->a -= other;
			return *this;
		}

		ColorType& operator+=(NumberType other) {
			this->r += other;
			this->g += other;
			this->b += other;
			this->a += other;
			return *this;
		}

		ColorType& operator*=(NumberType other) {
			this->r *= other;
			this->g *= other;
			this->b *= other;
			this->a *= other;
			return *this;
		}

		ColorType& operator/=(NumberType other) {
			this->r /= other;
			this->g /= other;
			this->b /= other;
			this->a /= other;
			return *this;
		}

		ColorType operator-() const {
			return ColorType(-this->r, -this->g, -this->b, -this->a);
		}

		bool operator==(const ColorType& other) const {
			return this->r == other.r && this->g == other.g && this->b == other.b && this->a == other.a;
		}

		bool operator!=(const ColorType& other) const {
			return !this->operator==(other);
		}
	};

	using Colorf = rawrbox::Color_t<float>;
	using Colori = rawrbox::Color_t<int>;
	using Colord = rawrbox::Color_t<double>;
	using Color = rawrbox::Colorf;

	template <class NumberType>
	class Colors_t {
	private:
		using ColorType = rawrbox::Color_t<NumberType>;

	public:
		[[nodiscard]] static inline constexpr ColorType Black() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(0.F, 0.F, 0.F, 1.F);
			} else {
				return ColorType(0, 0, 0, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType White() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(1.F, 1.F, 1.F, 1.F);
			} else {
				return ColorType(255, 255, 255, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Gray() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(0.81F, 0.8F, 0.75F, 1.F);
			} else {
				return ColorType(206, 204, 191, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Red() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(1, 0.32F, 0.32F, 1.F);
			} else {
				return ColorType(255, 82, 82, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Green() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(0.14F, 0.87F, 0.50F, 1.F);
			} else {
				return ColorType(36, 222, 128, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Blue() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(0.2F, 0.67F, 0.87F, 1.F);
			} else {
				return ColorType(51, 171, 222, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Orange() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(1, 0.47F, 0.24F, 1.F);
			} else {
				return ColorType(255, 120, 61, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Yellow() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(1, 0.9F, 0.25F, 1.F);
			} else {
				return ColorType(255, 230, 64, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Purple() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(1.F, 0.F, 1.F, 1.F);
			} else {
				return ColorType(255, 0, 255, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Brown() {
			if constexpr (std::is_floating_point_v<NumberType>) {
				return ColorType(0.52F, 0.35F, 0.19F, 1.F);
			} else {
				return ColorType(133, 88, 49, 255);
			}
		}

		[[nodiscard]] static inline constexpr ColorType Transparent() {
			return ColorType(0, 0, 0, 0);
		}
	};

	using Colorsf = rawrbox::Colors_t<float>;
	using Colorsi = rawrbox::Colors_t<int>;
	using Colorsd = rawrbox::Colors_t<double>;
	using Colors = rawrbox::Colorsf;
} // namespace rawrbox
