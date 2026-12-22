
#include <rawrbox/scripting/wrappers/mod.hpp>

namespace rawrbox {
	MODWrapper::MODWrapper(rawrbox::Mod* mod_) : _mod(mod_) {}

	// Can be a bit expensive to call this, since it will create a new table on the new env every time
	void MODWrapper::call(const std::string& method, const luabridge::LuaRef& ref) const {
		if (this->_mod == nullptr) throw std::runtime_error("Invalid mod reference");

		lua_State* modEnv = this->_mod->getEnvironment();
		luabridge::LuaRef func = luabridge::getGlobal(modEnv, method.c_str());
		if (!func.isValid()) throw std::runtime_error(fmt::format("Failed to find method {}", method));
		if (!func.isCallable()) throw std::runtime_error("Invalid method id, not callable");

		luabridge::LuaRef argTable = luabridge::newTable(modEnv);
		rawrbox::LuaUtils::getVariadicArgs(ref, argTable);

		rawrbox::LuaResult result = rawrbox::LuaUtils::call(func, argTable);
		if (result.hasFailed()) fmt::print("Lua error\n  └── {}\n", result.errorMessage());
		// TODO: SUPPORT RETURN ARGUMENTS
	}

	std::string MODWrapper::getID() const {
		if (this->_mod == nullptr) throw std::runtime_error("Invalid mod reference");
		return this->_mod->getID();
	}

	std::string MODWrapper::getFolder() const {
		if (this->_mod == nullptr) throw std::runtime_error("Invalid mod reference");
		return this->_mod->getFolder().generic_string();
	}

	std::string MODWrapper::getEntryFilePath() const {
		if (this->_mod == nullptr) throw std::runtime_error("Invalid mod reference");
		return this->_mod->getEntryFilePath();
	}

	luabridge::LuaRef MODWrapper::getMetadata(lua_State* L) const {
		if (this->_mod == nullptr) throw std::runtime_error("Invalid mod reference");
		const rawrbox::ModMetadata& metadata = this->_mod->getMetadata();

		luabridge::LuaRef table = luabridge::newTable(L);

		table["name"] = metadata.name;
		table["author"] = metadata.author;

		if (metadata.description.has_value()) table["description"] = metadata.description.value();
		if (metadata.repo.has_value()) table["repo"] = metadata.repo.value();

		table["priority"] = metadata.priority;

		return table;
	}

	void MODWrapper::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginClass<rawrbox::MODWrapper>("mod")
		    .addFunction("call", &MODWrapper::call)
		    .addFunction("getID", &MODWrapper::getID)
		    .addFunction("getFolder", &MODWrapper::getFolder)
		    .addFunction("getEntryFilePath", &MODWrapper::getEntryFilePath)
		    .addFunction("getMetadata", &MODWrapper::getMetadata)
		    .endClass();
	}
} // namespace rawrbox