
#include <rawrbox/bass/scripting/wrappers/instance.hpp>
#include <rawrbox/bass/sound/instance.hpp>

namespace rawrbox {
	void SoundInstanceWrapper::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginClass<rawrbox::SoundInstance>("SoundInstance")

		    .addFunction("play", &rawrbox::SoundInstance::play)
		    .addFunction("pause", &rawrbox::SoundInstance::pause)
		    .addFunction("stop", &rawrbox::SoundInstance::stop)

		    // UTILS ----
		    .addFunction("id", &rawrbox::SoundInstance::id)
		    .addFunction("isValid", &rawrbox::SoundInstance::isValid)
		    .addFunction("isCreated", &rawrbox::SoundInstance::isCreated)
		    .addFunction("is3D", &rawrbox::SoundInstance::is3D)

		    .addFunction("getTempo", &rawrbox::SoundInstance::getTempo)
		    .addFunction("getVolume", &rawrbox::SoundInstance::getVolume)
		    .addFunction("getSeek", &rawrbox::SoundInstance::getSeek)
		    .addFunction("isLooping", &rawrbox::SoundInstance::isLooping)
		    .addFunction("isPlaying", &rawrbox::SoundInstance::isPlaying)
		    .addFunction("isPaused", &rawrbox::SoundInstance::isPaused)
		    .addFunction("isHTTPStream", &rawrbox::SoundInstance::isHTTPStream)

		    .addFunction("getFFT", [](rawrbox::SoundInstance& self, int length, lua_State* L) {
			    return rawrbox::LuaUtils::vectorToTable(L, self.getFFT(length));
		    })

		    .addFunction("getPosition", &rawrbox::SoundInstance::getPosition)

		    .addFunction("setBeatSettings", &rawrbox::SoundInstance::setBeatSettings)
		    .addFunction("setVolume", &rawrbox::SoundInstance::setVolume)
		    .addFunction("setTempo", &rawrbox::SoundInstance::setTempo)
		    .addFunction("seek", &rawrbox::SoundInstance::seek)
		    .addFunction("setLooping", &rawrbox::SoundInstance::setLooping)
		    .addFunction("setPosition", &rawrbox::SoundInstance::setPosition)
		    .addFunction("set3D", &rawrbox::SoundInstance::set3D)
		    // ------

		    // CALLBACKS ---
		    .addFunction("onBEAT", [](rawrbox::SoundInstance* self, const luabridge::LuaRef& callback) {
			    if (self == nullptr) throw std::runtime_error("Failed to get instance");
			    if (!callback.isCallable()) throw std::runtime_error("Invalid callback");

			    self->onBEAT += [callback](double beat) { rawrbox::LuaUtils::call(callback, beat); };
		    })
		    .addFunction("onBPM", [](rawrbox::SoundInstance* self, const luabridge::LuaRef& callback) {
			    if (self == nullptr) throw std::runtime_error("Failed to get instance");
			    if (!callback.isCallable()) throw std::runtime_error("Invalid callback");

			    self->onBPM += [callback](float beat) { rawrbox::LuaUtils::call(callback, beat); };
		    })
		    .addFunction("onEnd", [](rawrbox::SoundInstance* self, const luabridge::LuaRef& callback) {
			    if (self == nullptr) throw std::runtime_error("Failed to get instance");
			    if (!callback.isCallable()) throw std::runtime_error("Invalid callback");

			    self->onEnd += [callback]() { rawrbox::LuaUtils::call(callback); };
		    })
		    // ------
		    .endClass();
	}
} // namespace rawrbox
