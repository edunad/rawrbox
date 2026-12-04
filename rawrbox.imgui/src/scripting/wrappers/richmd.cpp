#ifdef RAWRBOX_IMGUI_RICHMD
	#include <rawrbox/imgui/scripting/wrappers/richmd.hpp>

	#include <imgui_rich_md/rich_md.h>

namespace rawrbox {
	// RENDER ----
	void RICHMDWrapper::render(const std::string& text) { RichMd::Render(text); }
	// ---------

	void RICHMDWrapper::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginNamespace("richmd", {})

		    // RENDER ----
		    .addFunction("render", &RICHMDWrapper::render)
		    // ---------

		    .endNamespace();
	}
} // namespace rawrbox
#endif
