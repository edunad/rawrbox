#pragma once

#include <rawrbox/imgui/scripting/wrappers/imgui.hpp>
#include <rawrbox/imgui/scripting/wrappers/implot.hpp>
#include <rawrbox/imgui/scripting/wrappers/richmd.hpp>
#include <rawrbox/scripting/plugin.hpp>

#include <stdexcept>

namespace rawrbox {
	class IMGUIPlugin : public rawrbox::ScriptingPlugin {
	public:
		void registerGlobal(lua_State* L) override {
			if (L == nullptr) throw std::runtime_error("Tried to register plugin on invalid mod!");

			rawrbox::IMGUIWrapper::registerLua(L);
#ifdef RAWRBOX_IMGUI_IMPLOT
			rawrbox::IMPLOTWrapper::registerLua(L);
#endif
#ifdef RAWRBOX_IMGUI_RICHMD
			rawrbox::RICHMDWrapper::registerLua(L);
#endif
		}

		void loadLibraries(lua_State* L) override {
			if (L == nullptr) throw std::runtime_error("Tried to register plugin on invalid mod!");

			rawrbox::LuaUtils::compileAndLoadFile(L, "RawrBox::Enums::IMGUI", "./lua/enums/imgui.lua");
#ifdef RAWRBOX_IMGUI_IMPLOT
			rawrbox::LuaUtils::compileAndLoadFile(L, "RawrBox::Enums::IMPLOT", "./lua/enums/implot.lua");
#endif
		}
	};
} // namespace rawrbox