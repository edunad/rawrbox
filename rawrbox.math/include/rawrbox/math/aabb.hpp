#pragma once

#include <rawrbox/math/vector2.hpp>

namespace rawrbox {
	template <class NumberType>
		requires(std::is_integral_v<NumberType> || std::is_floating_point_v<NumberType>)
	class AABB_t {
	protected:
		using AABBType = AABB_t<NumberType>;

	public:
		rawrbox::Vector2_t<NumberType> pos = {};
		rawrbox::Vector2_t<NumberType> size = {};

		AABB_t() = default;

		constexpr AABB_t(NumberType x_, NumberType y_, NumberType w_, NumberType h_) : pos(x_, y_), size(w_, h_) {}
		constexpr AABB_t(const rawrbox::Vector2_t<NumberType>& pos_, const rawrbox::Vector2_t<NumberType>& size_) : pos(pos_), size(size_) {}

		[[nodiscard]] NumberType surfaceArea() const {
			return this->size.x * this->size.y;
		}

		[[nodiscard]] NumberType top() const {
			return this->pos.y;
		}

		[[nodiscard]] NumberType right() const {
			return this->pos.x + this->size.x;
		}

		[[nodiscard]] NumberType left() const {
			return this->pos.x;
		}

		[[nodiscard]] NumberType bottom() const {
			return this->pos.y + this->size.y;
		}

		[[nodiscard]] bool valid() const { return this->size.x > 0 && this->size.y > 0; }
		[[nodiscard]] bool empty() const { return this->pos == 0 && this->size == 0; }
		[[nodiscard]] bool contains(const rawrbox::Vector2_t<NumberType>& pos_) const {
			return pos_.x >= this->pos.x &&                // left
			       pos_.y >= this->pos.y &&                // top
			       pos_.x <= this->pos.x + this->size.x && // right
			       pos_.y <= this->pos.y + this->size.y;   // bottom
		}

		[[nodiscard]] bool contains(const AABB_t<NumberType>& b) const {
			return b.pos.x >= this->pos.x && b.pos.y >= this->pos.y && b.right() <= this->right() && b.bottom() <= this->bottom();
		}

		[[nodiscard]] bool overlaps(const AABB_t<NumberType>& b) const {
			return (this->pos.x <= (b.pos.x + b.size.x) && (this->pos.x + this->size.x) >= b.pos.x &&
				this->pos.y <= (b.pos.y + b.size.y) && (this->pos.y + this->size.y) >= b.pos.y);
		}

		void combine(const AABBType& other) {
			const NumberType left = std::min(this->left(), other.left());
			const NumberType top = std::min(this->top(), other.top());

			this->size = {std::max(this->right(), other.right()) - left, std::max(this->bottom(), other.bottom()) - top};
			this->pos = {left, top};
		}

		[[nodiscard]] static AABB_t<NumberType> intersects(const AABB_t<NumberType>& a, const AABB_t<NumberType>& b) {
			AABB_t<NumberType> result;

			if (a.overlaps(b)) {
				result.pos.x = std::max(a.pos.x, b.pos.x);
				result.size.x = std::min(a.pos.x + a.size.x, b.pos.x + b.size.x) - result.pos.x;
				result.pos.y = std::max(a.pos.y, b.pos.y);
				result.size.y = std::min(a.pos.y + a.size.y, b.pos.y + b.size.y) - result.pos.y;
			}

			return result;
		}

		[[nodiscard]] AABB_t<NumberType> mask(const AABB_t<NumberType>& other) const {
			AABBType masked = *this;

			if (masked.right() < other.left()) masked = {other.left(), other.top(), 0, 0};
			if (masked.bottom() < other.top()) masked = {other.left(), other.top(), 0, 0};
			if (masked.top() > other.bottom()) masked = {other.left(), other.top(), 0, 0};
			if (masked.left() > other.right()) masked = {other.left(), other.top(), 0, 0};

			if (masked.left() < other.left()) {
				masked.size.x -= other.left() - std::abs(masked.left());
				masked.pos.x = other.left();
			}
			if (masked.top() < other.top()) {
				masked.size.y -= other.top() - std::abs(masked.top());
				masked.pos.y = other.top();
			}

			if (masked.right() > other.right()) masked.size.x = other.right() - masked.left();
			if (masked.bottom() > other.bottom()) masked.size.y = other.bottom() - masked.top();

			return masked;
		}

		template <class ReturnType>
			requires(!std::is_same_v<NumberType, ReturnType>)
		AABB_t<ReturnType> cast() const {
			return {this->pos.template cast<ReturnType>(), this->size.template cast<ReturnType>()};
		}

		AABBType operator*(NumberType other) const { return AABBType(this->pos * other, this->size * other); }

		bool operator==(const AABBType& other) const { return this->pos == other.pos && this->size == other.size; }
		bool operator!=(const AABBType& other) const { return !this->operator==(other); }
	};

	using AABBd = rawrbox::AABB_t<double>;
	using AABBf = rawrbox::AABB_t<float>;
	using AABBi = rawrbox::AABB_t<int>;
	using AABBu = rawrbox::AABB_t<uint32_t>;
	using AABB = rawrbox::AABBf;
} // namespace rawrbox