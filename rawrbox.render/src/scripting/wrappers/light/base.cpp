
#include <rawrbox/render/lights/base.hpp>
#include <rawrbox/render/scripting/wrappers/light/base.hpp>
namespace rawrbox {
	void LightBaseWrapper::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginClass<rawrbox::LightBase>("Light")

		    .addFunction("setColor", &rawrbox::LightBase::setColor)
		    .addFunction("getColor", &rawrbox::LightBase::getColor)

		    .addFunction("getData", &rawrbox::LightBase::getData)

		    .addFunction("getRadius", &rawrbox::LightBase::getRadius)
		    .addFunction("setRadius", &rawrbox::LightBase::setRadius)

		    .addFunction("getIntensity", &rawrbox::LightBase::getIntensity)
		    .addFunction("setIntensity", &rawrbox::LightBase::setIntensity)

		    .addFunction("id", &rawrbox::LightBase::id)

		    .addFunction("isActive", &rawrbox::LightBase::isActive)
		    .addFunction("setActive", &rawrbox::LightBase::setActive)

		    .addFunction("getPos", &rawrbox::LightBase::getPos)
		    .addFunction("setPos", &rawrbox::LightBase::setPos)

		    .addFunction("getOffsetPos", &rawrbox::LightBase::getOffsetPos)
		    .addFunction("setOffsetPos", &rawrbox::LightBase::setOffsetPos)

		    .addFunction("getWorldPos", &rawrbox::LightBase::getWorldPos)
		    .addFunction("getType", &rawrbox::LightBase::getType)

		    .addFunction("getDirection", &rawrbox::LightBase::getDirection)
		    .addFunction("setDirection", &rawrbox::LightBase::setDirection)

		    .addFunction("castShadows", &rawrbox::LightBase::castShadows)
		    .addFunction("setCastShadows", &rawrbox::LightBase::setCastShadows)

		    .addFunction("getShadowLodBias", &rawrbox::LightBase::getShadowLodBias)
		    .addFunction("setShadowLodBias", &rawrbox::LightBase::setShadowLodBias)
		    .endClass();
	}
} // namespace rawrbox