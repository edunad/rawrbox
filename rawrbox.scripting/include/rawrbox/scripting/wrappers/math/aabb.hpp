#pragma once

#include <rawrbox/math/aabb.hpp>
#include <rawrbox/scripting/utils/lua.hpp>

namespace rawrbox {
	class AABBWrapper {
		template <typename T = int>
			requires(std::is_integral_v<T> || std::is_floating_point_v<T>)
		static void registerTemplate(lua_State* L, const std::string& name) {
			using AABBT = rawrbox::AABB_t<T>;

			auto classDef = luabridge::getGlobalNamespace(L)
					    .beginClass<AABBT>(name.c_str());

			classDef.template addConstructor<void(), void(AABBT), void(T, T, T, T), void(const rawrbox::Vector2_t<T>&, const rawrbox::Vector2_t<T>&)>()

			    .addProperty("position", &AABBT::pos)
			    .addProperty("size", &AABBT::size)

			    .addFunction("surfaceArea", &AABBT::surfaceArea)
			    .addFunction("top", &AABBT::top)
			    .addFunction("right", &AABBT::right)
			    .addFunction("left", &AABBT::left)
			    .addFunction("bottom", &AABBT::bottom)
			    .addFunction("empty", &AABBT::empty)
			    .addFunction("valid", &AABBT::valid)

			    .addFunction("contains",
				luabridge::overload<const rawrbox::Vector2_t<T>&>(&AABBT::contains),
				luabridge::overload<const AABBT&>(&AABBT::contains))
			    .addFunction("overlaps", &AABBT::overlaps)

			    .addFunction("intersects", &AABBT::intersects)

			    .addFunction("__mul", &AABBT::operator*)
			    .addFunction("__eq", &AABBT::operator==)
			    .addFunction("__ne", &AABBT::operator!=);

			if constexpr (std::is_signed_v<T>) {
				classDef.addFunction("mask", &AABBT::mask);
			}

			classDef.endClass();
		}

	public:
		static void registerLua(lua_State* L);
	};
} // namespace rawrbox
