#pragma once

#include <rawrbox/bass/manager.hpp>
#include <rawrbox/bass/scripting/wrappers/instance.hpp>
#include <rawrbox/scripting/plugin.hpp>

#ifdef RAWRBOX_RESOURCES
	#include <rawrbox/resources/manager.hpp>
#endif

namespace rawrbox {
	class BASScripting : public rawrbox::ScriptingPlugin {
	public:
		void registerTypes(lua_State* L) override {
			rawrbox::SoundInstanceWrapper::registerLua(L);
		}

		void registerGlobal(lua_State* L) override {
			luabridge::getGlobalNamespace(L)
			    .beginNamespace("bass", {})

			    // UTILS -----
			    .addFunction("getMasterVolume", &rawrbox::BASS::getMasterVolume)
			    .addFunction("setMasterVolume", &rawrbox::BASS::setMasterVolume)
			    .addFunction("setListenerLocation", &rawrbox::BASS::setListenerLocation)
			    // -----

			    // LOAD -----
			    .addFunction("loadSound", [](const std::string& path, std::optional<uint32_t> flags, lua_State* L) {
				    const std::expected<std::filesystem::path, std::string> fixedPath = rawrbox::LuaUtils::resolveContent(path, L);
				    if (!fixedPath) throw std::runtime_error(fixedPath.error());

#ifdef RAWRBOX_RESOURCES
				    if (!rawrbox::RESOURCES::isLoaded(fixedPath.value())) {
					    fmt::print("Loading '{}' RUNTIME! You should load content on the mod's load stage!\n", fixedPath.value().generic_string());
				    }
#endif
				    rawrbox::SoundBase* sound = rawrbox::BASS::loadSound(fixedPath.value(), flags.value_or(0));
				    if (sound == nullptr) throw std::runtime_error(fmt::format("Failed to load sound '{}'", path));

				    return sound->createInstance();
			    })
			    .addFunction("loadHTTPSound", [](const std::string& url, std::optional<uint32_t> flags) {
				    rawrbox::SoundBase* sound = rawrbox::BASS::loadHTTPSound(url, flags.value_or(0));
				    if (sound == nullptr) throw std::runtime_error(fmt::format("[RawrBox-Resources] Failed to load http sound '{}'", url));

				    return sound->createInstance();
			    })
			    // ---------

			    .endNamespace();
		}

		void loadLibraries(lua_State* L) override {
			if (L == nullptr) throw std::runtime_error("Tried to register plugin on invalid mod!");
			rawrbox::LuaUtils::compileAndLoadFile(L, "RawrBox::Enums::BASS", "./lua/enums/bass.lua");
		}
	};
} // namespace rawrbox
