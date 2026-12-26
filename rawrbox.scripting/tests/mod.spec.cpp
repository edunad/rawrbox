#include <rawrbox/scripting/manager.hpp>
#include <rawrbox/scripting/mod.hpp>
#include <rawrbox/utils/i18n.hpp>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace rawrbox {
	static short readModPriority(const std::string& json) {
		const std::string folder = "./rawrbox-tests-mod";
		std::filesystem::create_directories(folder);

		std::ofstream(folder + "/mod.json", std::ios::binary | std::ios::trunc) << json;
		const auto metadata = rawrbox::SCRIPTING::loadMetadata(folder);
		if (!metadata) throw std::runtime_error(metadata.error());

		return metadata->priority;
	}
} // namespace rawrbox

TEST_CASE("Mod should behave as expected", "[rawrbox::Mod]") {
	SECTION("rawrbox::Mod::Mod") {
		rawrbox::Mod mod = {"my_mod", "./my_mod", {}};

		REQUIRE(mod.getFolder() == "./my_mod");
		REQUIRE(mod.getID() == "my_mod");
		REQUIRE(Luau::CodeGen::isNativeExecutionEnabled(mod.getEnvironment()));
	}

	SECTION("rawrbox::Mod::init") {
		rawrbox::Mod mod = {"my_mod", "./my_mod", {}};
		luaL_openlibs(mod.getEnvironment());

		REQUIRE_NOTHROW(mod.init());
	}

	SECTION("rawrbox::SCRIPTING::loadMetadata") {
		REQUIRE(rawrbox::readModPriority("{}") == 0);

		REQUIRE(rawrbox::readModPriority(R"({"priority": 10})") == 10);
		REQUIRE(rawrbox::readModPriority(R"({"priority": -5})") == -5);
		REQUIRE(rawrbox::readModPriority(R"({"priority": 32767})") == 32767);
		REQUIRE(rawrbox::readModPriority(R"({"priority": -32768})") == -32768);

		REQUIRE_THROWS(rawrbox::readModPriority(R"({"priority": 32768})"));
		REQUIRE_THROWS(rawrbox::readModPriority(R"({"priority": -32769})"));
		REQUIRE_THROWS(rawrbox::readModPriority(R"({"priority": 1.5})"));
		REQUIRE_THROWS(rawrbox::readModPriority(R"({"priority": "high"})"));

		REQUIRE(rawrbox::readModPriority(R"({"name": "my mod", "priority": 2})") == 2);
		// ---------
		std::ofstream("./rawrbox-tests-mod/mod.json", std::ios::binary | std::ios::trunc) << R"({"name": "My Mod", "author": "FailCake", "version": "1.2.0", "description": "A test mod", "repo": "https://github.com/edunad/rawrbox"})";

		const auto full = rawrbox::SCRIPTING::loadMetadata("./rawrbox-tests-mod");
		REQUIRE(full.has_value());
		REQUIRE(full->name == "My Mod");
		REQUIRE(full->author == "FailCake");
		REQUIRE(full->version == "1.2.0");
		REQUIRE(full->description == "A test mod");
		REQUIRE(full->repo == "https://github.com/edunad/rawrbox");
		REQUIRE(full->priority == 0);

		std::ofstream("./rawrbox-tests-mod/mod.json", std::ios::binary | std::ios::trunc) << R"({"name": "My Mod", "author": "FailCake"})";

		const auto minimal = rawrbox::SCRIPTING::loadMetadata("./rawrbox-tests-mod");
		REQUIRE(minimal.has_value());
		REQUIRE(minimal->version.empty());
		REQUIRE_FALSE(minimal->description.has_value());
		REQUIRE_FALSE(minimal->repo.has_value());
		// ---------

		rawrbox::Mod mod = {"my_mod", "./my_mod", {.name = "My Mod", .priority = 3}};
		REQUIRE(mod.getMetadata().name == "My Mod");
		REQUIRE(mod.getMetadata().priority == 3);

		std::filesystem::remove_all("./rawrbox-tests-mod");
	}

	SECTION("rawrbox::Mod::load") {
		rawrbox::Mod mod = {"my_mod", "./my_mod", {}};
		luaL_openlibs(mod.getEnvironment());

		REQUIRE_THROWS(mod.load());

		REQUIRE_NOTHROW(mod.init());
		REQUIRE_NOTHROW(mod.script("return true"));

		REQUIRE(!mod.call("test").has_value());
		REQUIRE_NOTHROW(mod.script("function MOD:test() return true end"));

		REQUIRE(mod.call("test").has_value());
		for (size_t i = 0; i < 10000; i++)
			REQUIRE(mod.call("test").value().wasOk());

		REQUIRE_NOTHROW(mod.gc());
	}

	SECTION("rawrbox::ScriptingSettings::libraries") {
		const std::string folder = "./rawrbox-tests-libraries";
		std::filesystem::create_directories(folder);

		std::ofstream(folder + "/init.luau", std::ios::binary | std::ios::trunc) << R"(
			local missing = hooks == nil and timer == nil and time == nil and engine == nil and mod == nil and json == nil and Vector2 == nil and string.vformat == nil
			local present = print ~= nil and include ~= nil and i18n ~= nil and i18n.get ~= nil and i18n.find ~= nil and i18n.setLanguage ~= nil
			RESULT = (missing and present) and 1 or 0
		)";

		rawrbox::SCRIPTING::init({.libraries = rawrbox::ScriptingLibraries::I18N});
		REQUIRE(rawrbox::SCRIPTING::hasLibrary(rawrbox::ScriptingLibraries::I18N));
		REQUIRE_FALSE(rawrbox::SCRIPTING::hasLibrary(rawrbox::ScriptingLibraries::HOOKS));
		REQUIRE_FALSE(rawrbox::SCRIPTING::hasLibrary(rawrbox::ScriptingLibraries::I18N | rawrbox::ScriptingLibraries::HOOKS));

		auto* mod = rawrbox::SCRIPTING::loadMod("libraries", folder);
		REQUIRE(mod != nullptr);
		REQUIRE(rawrbox::SCRIPTING::getMod(mod->getEnvironment()) == mod);

		lua_getglobal(mod->getEnvironment(), "RESULT");
		REQUIRE(lua_tonumber(mod->getEnvironment(), -1) == 1);
		lua_pop(mod->getEnvironment(), 1);

		REQUIRE(rawrbox::SCRIPTING::unloadMod(std::string("libraries")));
		rawrbox::SCRIPTING::init({});
		REQUIRE(rawrbox::SCRIPTING::hasLibrary(rawrbox::ScriptingLibraries::ALL));

		std::filesystem::remove_all(folder);
	}

	SECTION("rawrbox::SCRIPTING::loadI18N") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
		REQUIRE_NOTHROW(rawrbox::SCRIPTING::init({.libraries = rawrbox::ScriptingLibraries::I18N}));

		const std::string root = "./rawrbox-tests-i18n-mods";
		std::filesystem::create_directories(root + "/mod-a/i18n/subpack/nested");
		std::filesystem::create_directories(root + "/mod-b/i18n/subpack");

		std::ofstream(root + "/mod-a/mod.json", std::ios::binary | std::ios::trunc) << R"({"name": "Mod A", "priority": 10})";
		std::ofstream(root + "/mod-a/init.luau", std::ios::binary | std::ios::trunc) << "RESULT = 1";
		std::ofstream(root + "/mod-a/i18n/en.json", std::ios::binary | std::ios::trunc) << R"({"hello": "hi from a"})";
		std::ofstream(root + "/mod-a/i18n/subpack/en.json", std::ios::binary | std::ios::trunc) << R"({"deep": "subpack a"})";
		std::ofstream(root + "/mod-a/i18n/subpack/nested/en.json", std::ios::binary | std::ios::trunc) << R"({"deep": "hidden"})";

		std::ofstream(root + "/mod-b/mod.json", std::ios::binary | std::ios::trunc) << R"({"name": "Mod B"})";
		std::ofstream(root + "/mod-b/init.luau", std::ios::binary | std::ios::trunc) << "RESULT = 1";
		std::ofstream(root + "/mod-b/i18n/subpack/en.json", std::ios::binary | std::ios::trunc) << R"({"deep": "subpack b"})";

		const auto mods = rawrbox::SCRIPTING::loadMods(root);
		REQUIRE(mods.size() == 2);

		REQUIRE(rawrbox::I18N::get("mod-a", "hello") == "hi from a");
		REQUIRE(rawrbox::I18N::get("subpack", "deep") == "subpack b");
		REQUIRE(rawrbox::I18N::get("nested", "deep") == "$I18N FOR LANGUAGE 'nested-en' NOT FOUND$");
		REQUIRE(rawrbox::I18N::getLanguages("subpack") == std::vector<std::string>{"en"});

		for (const auto* mod : mods) {
			REQUIRE(rawrbox::SCRIPTING::unloadMod(std::string(mod->getID())));
		}

		rawrbox::SCRIPTING::init({});
		std::filesystem::remove_all(root);
	}

	SECTION("rawrbox::SCRIPTING::init") {
		const rawrbox::LuaDebugLevel previous = rawrbox::LuaUtils::getDebugLevel();

		rawrbox::SCRIPTING::init({.timeLimitMs = 50, .debugLevel = rawrbox::LuaDebugLevel::FULL});
		REQUIRE(rawrbox::LuaUtils::getTimeLimit() == 50);
		REQUIRE(rawrbox::LuaUtils::getDebugLevel() == rawrbox::LuaDebugLevel::FULL);

		rawrbox::SCRIPTING::init({});
		REQUIRE(rawrbox::LuaUtils::getTimeLimit() == 0);
		REQUIRE(rawrbox::LuaUtils::getDebugLevel() == rawrbox::LuaDebugLevel::LINES);

		rawrbox::SCRIPTING::init({.debugLevel = previous});
		REQUIRE(rawrbox::LuaUtils::getDebugLevel() == previous);
	}
}