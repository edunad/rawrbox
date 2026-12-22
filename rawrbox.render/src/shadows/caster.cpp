#include <rawrbox/render/shadows/caster.hpp>
#include <rawrbox/render/shadows/manager.hpp>

#include <bit>

namespace rawrbox {
	// HASH ---
	void ShadowHash::add(uint64_t data) {
		this->value = (this->value ^ data) * 0x9E3779B97F4A7C15ULL;
		this->value ^= this->value >> 32U;
	}

	void ShadowHash::add(const rawrbox::Matrix4x4& matrix) {
		for (size_t i = 0; i < matrix.mtx.size(); i += 2) {
			this->add((static_cast<uint64_t>(std::bit_cast<uint32_t>(matrix.mtx[i])) << 32U) | std::bit_cast<uint32_t>(matrix.mtx[i + 1]));
		}
	}
	// -----------

	ShadowCaster::~ShadowCaster() {
		if (this->_shadowMode == rawrbox::ShadowMode::NONE) return;
		rawrbox::SHADOWS::remove(*this);
	}

	void ShadowCaster::setShadowMode(rawrbox::ShadowMode mode) {
		if (this->_shadowMode == mode) return;

		const rawrbox::ShadowMode prev = this->_shadowMode;
		this->_shadowMode = mode;

		if (mode == rawrbox::ShadowMode::NONE) {
			rawrbox::SHADOWS::remove(*this);
		} else if (prev == rawrbox::ShadowMode::NONE) {
			rawrbox::SHADOWS::add(*this);
		}
	}

	rawrbox::ShadowMode ShadowCaster::getShadowMode() const { return this->_shadowMode; }
} // namespace rawrbox