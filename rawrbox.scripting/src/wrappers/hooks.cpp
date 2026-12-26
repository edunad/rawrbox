#include <rawrbox/scripting/wrappers/hooks.hpp>

#include <algorithm>
#include <iterator>

namespace rawrbox {
	// PRIVATE -----
	std::unordered_map<std::string, rawrbox::Hooks::HookList, rawrbox::StringHash, std::equal_to<>> Hooks::_hooks = {};
	uint64_t Hooks::_breakPoint = 0;
	// -------------

	// LOGGER ------
	std::unique_ptr<rawrbox::Logger> Hooks::_logger = std::make_unique<rawrbox::Logger>("RawrBox-Hooks");
	// -------------

	int Hooks::callLua(lua_State* L) {
		size_t length = 0;

		const char* name = luaL_checklstring(L, 1, &length);
		const std::string_view id(name, length);

		const auto& fnd = Hooks::_hooks.find(id);
		if (fnd == Hooks::_hooks.end()) return 0;
		ZoneTransientN(zone, fnd->first.c_str(), true);

		const int args = lua_gettop(L) - 1;
		const HookList hooks = fnd->second;

		for (const rawrbox::Hook& hook : *hooks) {
			ZoneTransientN(hookZone, hook.name.c_str(), true);

			lua_State* target = hook.func.state();
			const int top = lua_gettop(target);

			hook.func.push(target);

			bool copied = true;
			for (int i = 0; i < args; i++) {
				const std::expected<void, std::string> arg = rawrbox::LuaUtils::copy(L, i + 2, target);
				if (arg) continue;

				Hooks::_logger->error("Hook '{}' handler '{}' skipped\n  └── Argument #{}: {}", id, hook.name, i + 1, arg.error());
				copied = false;
				break;
			}

			if (!copied) {
				lua_settop(target, top);
				continue;
			}

			const rawrbox::LuaUtils::TimeLimit limit(target);

			if (lua_pcall(target, args, 1, 0) != LUA_OK) {
				Hooks::_logger->error("Hook '{}' handler '{}' failed\n  └── {}", id, hook.name, rawrbox::LuaUtils::getError(target));
				lua_settop(target, top);
				continue;
			}

			if (lua_isnil(target, -1)) {
				lua_settop(target, top);
				continue;
			}

			if (target == L) return 1;

			const std::expected<void, std::string> result = rawrbox::LuaUtils::copy(target, -1, L);

			lua_settop(target, top);
			if (result) return 1;

			Hooks::_logger->error("Hook '{}' handler '{}' break failed\n  └── {}", id, hook.name, result.error());
		}

		return 0;
	}

	void Hooks::add(const std::string& id, const std::string& name, const luabridge::LuaRef& func) {
		if (!func.isCallable()) throw std::runtime_error("Invalid callback");

		const luabridge::LuaRef handler = rawrbox::LuaUtils::toMainThread(func);

		HookList& list = Hooks::_hooks[id];
		std::vector<rawrbox::Hook> arr = list == nullptr ? std::vector<rawrbox::Hook>{} : *list; // Copy

		const auto& hook = std::ranges::lower_bound(arr, name, {}, &rawrbox::Hook::name);
		if (hook != arr.end() && hook->name == name) {
			hook->func = handler;
		} else {
			arr.emplace(hook, name, handler, ++Hooks::_breakPoint);
		}

		list = std::make_shared<const std::vector<rawrbox::Hook>>(std::move(arr));
	}

	void Hooks::destroy(const std::string& id, const std::string& name) {
		const auto& nameMap = Hooks::_hooks.find(id);
		if (nameMap == Hooks::_hooks.end()) return;

		const std::vector<rawrbox::Hook>& list = *nameMap->second;
		const auto& hook = std::ranges::find(list, name, &rawrbox::Hook::name);
		if (hook == list.end()) return;

		std::vector<rawrbox::Hook> arr(list.begin(), hook); // Copy
		arr.insert(arr.end(), std::next(hook), list.end());

		if (arr.empty()) {
			Hooks::_hooks.erase(nameMap);
			return;
		}

		nameMap->second = std::make_shared<const std::vector<rawrbox::Hook>>(std::move(arr));
	}

	bool Hooks::exists(const std::string& id, const std::string& name) {
		const auto& nameMap = Hooks::_hooks.find(id);
		return nameMap != Hooks::_hooks.end() && std::ranges::any_of(*nameMap->second, [&name](const auto& elem) {
			return elem.name == name;
		});
	}

	void Hooks::clear(lua_State* L) {
		if (L == nullptr) {
			Hooks::_hooks.clear();
			return;
		}

		Hooks::removeIf([L](const rawrbox::Hook& elem) {
			return lua_mainthread(elem.func.state()) == lua_mainthread(L);
		});
	}

	uint64_t Hooks::getBreakPoint() {
		return Hooks::_breakPoint;
	}

	void Hooks::removeUntil(uint64_t breakPoint) {
		Hooks::removeIf([breakPoint](const rawrbox::Hook& elem) { return elem.breakPoint > breakPoint; });
	}

	void Hooks::removeIf(const std::function<bool(const rawrbox::Hook&)>& drop) {
		for (auto it = Hooks::_hooks.begin(); it != Hooks::_hooks.end();) {
			const std::vector<rawrbox::Hook>& list = *it->second;
			const auto& first = std::ranges::find_if(list, drop);

			if (first == list.end()) {
				it = std::next(it);
				continue;
			}

			std::vector<rawrbox::Hook> arr(list.begin(), first); // Copy
			std::ranges::copy_if(std::next(first), list.end(), std::back_inserter(arr), std::not_fn(drop));

			if (arr.empty()) {
				it = Hooks::_hooks.erase(it);
				continue;
			}

			it->second = std::make_shared<const std::vector<rawrbox::Hook>>(std::move(arr));
			it = std::next(it);
		}
	}

	// Utils ---
	size_t Hooks::count() { return Hooks::_hooks.size(); }
	bool Hooks::empty() { return Hooks::_hooks.empty(); }
	// ----

	void Hooks::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginNamespace("hooks", {})
		    .addFunction("call", &rawrbox::Hooks::callLua)
		    .addFunction("add", &rawrbox::Hooks::add)
		    .addFunction("destroy", &rawrbox::Hooks::destroy)
		    .addFunction("exists", &rawrbox::Hooks::exists)
		    .endNamespace();
	}
} // namespace rawrbox