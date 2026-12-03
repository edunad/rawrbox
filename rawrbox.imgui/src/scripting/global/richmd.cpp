#ifdef RAWRBOX_IMGUI_RICHMD
	#include <rawrbox/imgui/scripting/global/richmd.hpp>

	#include <imgui_rich_md/rich_md.h>

namespace rawrbox {
	// RENDER ----
	void RICHMDGlobal::render(const std::string& text) { RichMd::Render(text); }
	// ---------

	void RICHMDGlobal::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginNamespace("richmd", {})

		    // RENDER ----
		    .addFunction("render", &RICHMDGlobal::render)
		    // ---------

		    .endNamespace();
	}
} // namespace rawrbox
#endif
