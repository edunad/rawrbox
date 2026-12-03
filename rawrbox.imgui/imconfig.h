#pragma once

#include <stdexcept>
#include <string>

namespace rawrbox {
	class TextureBase;

	[[noreturn]] inline void imguiError(const char* expression) { throw std::runtime_error(std::string("IMGUI ERROR: ") + expression); }
} // namespace rawrbox

#define ImTextureID rawrbox::TextureBase*
#define ImDrawIdx   unsigned int
#define IMGUI_OVERRIDE_DRAWVERT_STRUCT_LAYOUT \
	struct ImDrawVert { \
		ImU32 textureID; \
		ImVec2 pos; \
		ImU32 col; \
		ImVec2 uv; \
		ImVec2 __padding__; \
	};

#define IM_ASSERT(_EXPR) ((_EXPR) ? (void)0 : rawrbox::imguiError(#_EXPR))
