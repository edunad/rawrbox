#pragma once

#include <rawrbox/imgui/scripting/global/imgui.hpp>
#include <rawrbox/imgui/scripting/global/implot.hpp>
#include <rawrbox/imgui/scripting/global/richmd.hpp>
#include <rawrbox/scripting/plugin.hpp>

#include <stdexcept>

namespace rawrbox {
	class IMGUIPlugin : public rawrbox::ScriptingPlugin {
	public:
		void registerGlobal(lua_State* L) override {
			if (L == nullptr) throw std::runtime_error("Tried to register plugin on invalid mod!");

			rawrbox::IMGUIGlobal::registerLua(L);
#ifdef RAWRBOX_IMGUI_IMPLOT
			rawrbox::IMPLOTGlobal::registerLua(L);
#endif
#ifdef RAWRBOX_IMGUI_RICHMD
			rawrbox::RICHMDGlobal::registerLua(L);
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
