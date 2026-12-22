#include <rawrbox/render/utils/uniform_cache.hpp>

namespace rawrbox {
	std::array<rawrbox::UniformCache::Generation, RB_RENDER_MAX_CONTEXTS> UniformCache::_generation = {};

	void UniformCache::reset() {
		++UniformCache::_generation[rawrbox::RenderThreadPool::contextIndex()].value;
	}

	void UniformCache::clear() {
		if (rawrbox::RenderThreadPool::isRecording())
			RAWRBOX_CRITICAL("'UniformCache::clear' cannot be called inside 'parallelRender'");
		for (rawrbox::UniformCache::Generation& generation : UniformCache::_generation)
			++generation.value;
	}
} // namespace rawrbox