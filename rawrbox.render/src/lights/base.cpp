#include <rawrbox/render/lights/manager.hpp>

namespace rawrbox {
	LightBase::LightBase(const rawrbox::Vector3f& pos, const rawrbox::Colorf& color, float radius) : _pos(pos), _color(color), _radius(radius) {};

	void LightBase::markDirty() const {
		if (this->getType() == rawrbox::LightType::DIRECTIONAL) {
			rawrbox::__LIGHT_DIRECTIONAL_DIRTY__ = true;
			return;
		}

		rawrbox::__LIGHT_DIRTY__ = true;
	}

	rawrbox::Colorf LightBase::getColor() const { return this->_color; }
	void LightBase::setColor(const rawrbox::Colorf& col) {
		if (this->_color == col) return;

		this->_color = col;
		this->markDirty();
	}

	float LightBase::getRadius() const { return this->_radius; }
	void LightBase::setRadius(float radius) {
		if (this->_radius == radius) return;

		this->_radius = radius;
		this->markDirty();
	}

	[[nodiscard]] float LightBase::getIntensity() const { return this->_intensity; }
	void LightBase::setIntensity(float intensity) {
		if (this->_intensity == intensity) return;

		this->_intensity = intensity;
		this->markDirty();
	}

	rawrbox::Vector4f LightBase::getData() const { return {}; }

	void LightBase::setId(size_t id) { this->_id = id; };
	size_t LightBase::id() const { return this->_id; };

	bool LightBase::isActive() const { return this->_isActive; }
	void LightBase::setActive(bool on) {
		if (this->_isActive == on) return;

		this->_isActive = on;
		rawrbox::__LIGHT_DIRTY__ = true;
	};

	const rawrbox::Vector3f& LightBase::getPos() const { return this->_pos; }
	void LightBase::setPos(const rawrbox::Vector3f& pos) {
		if (this->_pos == pos) return;

		this->_pos = pos;
		this->markDirty();
	}

	const rawrbox::Vector3f& LightBase::getOffsetPos() const { return this->_offset; }
	void LightBase::setOffsetPos(const rawrbox::Vector3f& pos) {
		if (this->_offset == pos) return;

		this->_offset = pos;
		this->markDirty();
	}

	rawrbox::Vector3f LightBase::getWorldPos() const { return this->getPos() + this->getOffsetPos(); }
	rawrbox::LightType LightBase::getType() const { return rawrbox::LightType::UNKNOWN; }

	const rawrbox::Vector3f& LightBase::getDirection() const { return this->_direction; };
	void LightBase::setDirection(const rawrbox::Vector3f& dir) {
		const float length = dir.length();

		const rawrbox::Vector3f direction = length > 0.F ? dir / length : dir;
		if (this->_direction == direction) return;

		this->_direction = direction;
		this->markDirty();
	}

	// SHADOWS ---
	bool LightBase::castShadows() const { return this->_castShadows; }
	void LightBase::setCastShadows(const bool cast) {
		if (this->_castShadows == cast) return;
		this->_castShadows = cast;

		rawrbox::__LIGHT_DIRTY__ = true;
	}

	std::optional<uint32_t> LightBase::getShadowSlot() const { return this->_shadowSlot; }
	void LightBase::setShadowSlot(const std::optional<uint32_t> slot) {
		if (this->_shadowSlot == slot) return;
		this->_shadowSlot = slot;

		rawrbox::__LIGHT_DIRTY__ = true;
	}

	float LightBase::getShadowLodBias() const { return this->_shadowLodBias; }
	void LightBase::setShadowLodBias(const float bias) { this->_shadowLodBias = bias; }
	// -----------
} // namespace rawrbox