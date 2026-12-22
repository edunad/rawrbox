#include <rawrbox/render/lights/spot.hpp>

namespace rawrbox {
	SpotLight::SpotLight(const rawrbox::Vector3f& pos, const rawrbox::Vector3f& direction, const rawrbox::Colorf& color, float penumbra, float umbra, float radius) : rawrbox::LightBase(pos, color, radius), _umbra(umbra), _penumbra(penumbra) {
		this->_direction = direction.normalized();
	};

	rawrbox::LightType SpotLight::getType() const { return rawrbox::LightType::SPOT; };
	rawrbox::Vector4f SpotLight::getData() const { return {this->_penumbra, this->_umbra, 0, 0}; }

	float SpotLight::getUmbra() const { return this->_umbra; };
	float SpotLight::getPenumbra() const { return this->_penumbra; };

} // namespace rawrbox
