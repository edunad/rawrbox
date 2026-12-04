#pragma once
#ifdef RAWRBOX_IMGUI_RICHMD
	#include <rawrbox/scripting/utils/lua.hpp>

	#include <string>

namespace rawrbox {
	class RICHMDWrapper {
	public:
		// RENDER ----
		static void render(const std::string& text);
		// ---------

		static void registerLua(lua_State* L);
	};
} // namespace rawrbox
#endif