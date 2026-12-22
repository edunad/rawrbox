
#include <rawrbox/render/models/instance.hpp>
#include <rawrbox/render/scripting/wrappers/models/instance.hpp>

namespace rawrbox {
	void InstanceWrapper::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginClass<rawrbox::Instance>("Instance")
		    .addConstructor<void(), void(rawrbox::Instance), void(const rawrbox::Matrix4x4&, const rawrbox::Colorf&, uint16_t, uint32_t)>()

		    .addFunction("getColor", &rawrbox::Instance::getColor)
		    .addFunction("setColor", &rawrbox::Instance::setColor)

		    .addFunction("getMatrix", &rawrbox::Instance::getMatrix)
		    .addFunction("setMatrix", &rawrbox::Instance::setMatrix)

		    .addFunction("getSlice", &rawrbox::Instance::getSlice)
		    .addFunction("setSlice", &rawrbox::Instance::setSlice)

		    .addFunction("getId", &rawrbox::Instance::getId)
		    .addFunction("setId", &rawrbox::Instance::setId)

		    .endClass();
	}
} // namespace rawrbox
