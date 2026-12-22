#include <rawrbox/render/cameras/base.hpp>
#include <rawrbox/render/scripting/wrappers/camera.hpp>

namespace rawrbox {
	void CameraWrapper::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginClass<rawrbox::CameraBase>("Camera")

		    // UTILS ----
		    .addFunction("setPos", &rawrbox::CameraBase::setPos)
		    .addFunction("getPos", &rawrbox::CameraBase::getPos)

		    .addFunction("setAngle", &rawrbox::CameraBase::setAngle)
		    .addFunction("getAngle", &rawrbox::CameraBase::getAngle)

		    .addFunction("getForward", &rawrbox::CameraBase::getForward)
		    .addFunction("getRight", &rawrbox::CameraBase::getRight)
		    .addFunction("getUp", &rawrbox::CameraBase::getUp)

		    .addFunction("getZFar", &rawrbox::CameraBase::getZFar)
		    .addFunction("getZNear", &rawrbox::CameraBase::getZNear)

		    .addFunction("getViewMtx", &rawrbox::CameraBase::getViewMtx)
		    .addFunction("getProjMtx", &rawrbox::CameraBase::getProjMtx)
		    .addFunction("getViewProjMtx", &rawrbox::CameraBase::getViewProjMtx)

		    .addFunction("worldToScreen", &rawrbox::CameraBase::worldToScreen)
		    .addFunction("screenToWorld", [](const rawrbox::CameraBase* camera, const rawrbox::Vector2f& screenPos) { return camera->screenToWorld(screenPos); })
		    .addFunction("screenRayDir", &rawrbox::CameraBase::screenRayDir)
		    // ----------------

		    // STATE ----
		    .addFunction("isEnabled", &rawrbox::CameraBase::isEnabled)
		    .addFunction("setEnabled", &rawrbox::CameraBase::setEnabled)

		    .addFunction("getLayers", &rawrbox::CameraBase::getLayers)
		    .addFunction("setLayers", &rawrbox::CameraBase::setLayers)
		    .addFunction("shouldRenderLayer", &rawrbox::CameraBase::shouldRenderLayer)
		    // ----------------

		    .endClass();
	}
} // namespace rawrbox
