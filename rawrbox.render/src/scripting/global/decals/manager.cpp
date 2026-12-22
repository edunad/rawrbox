
#include <rawrbox/render/decals/manager.hpp>
#include <rawrbox/render/scripting/global/decals/manager.hpp>

namespace rawrbox {
	void DecalsGlobal::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginNamespace("decals", {})

		    .addFunction("get", &rawrbox::DECALS::get)
		    .addFunction("count", &rawrbox::DECALS::count)
		    .addFunction("add", &rawrbox::DECALS::add)
		    .addFunction("clear", &rawrbox::DECALS::clear)
		    .addFunction("remove", &rawrbox::DECALS::remove)

		    .endNamespace();
	}
} // namespace rawrbox
