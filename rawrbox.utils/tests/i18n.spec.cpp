#include <rawrbox/utils/i18n.hpp>

#include <catch2/catch_test_macros.hpp>
#include <glaze/glaze.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

TEST_CASE("I18N should behave as expected", "[rawrbox::I18N]") {
	SECTION("rawrbox::I18N::language") {
		REQUIRE(rawrbox::I18N::getLanguage() == "en");
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("es"));
		REQUIRE(rawrbox::I18N::getLanguage() == "es");
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
	}

	SECTION("rawrbox::I18N::addToLanguagePack") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));

		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_override", "en", {{"test", "hello"}, {"test2", "cats are awesome!"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_override", "en", {{"test", "ola"}}));

		REQUIRE(rawrbox::I18N::get("pack_override", "test") == "ola");
		REQUIRE(rawrbox::I18N::get("pack_override", "test2") == "cats are awesome!");

		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("test-mod", "pt-BR", {{"test", "ola"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("pt-BR"));
		REQUIRE(rawrbox::I18N::get("test-mod", "test") == "ola");
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
	}

	SECTION("rawrbox::I18N::fallback") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));

		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_fallback", "en", {{"translated", "hello"}, {"english", "world"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_fallback", "pt", {{"translated", "ola"}}));

		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("pt"));
		REQUIRE(rawrbox::I18N::get("pack_fallback", "translated") == "ola");
		REQUIRE(rawrbox::I18N::get("pack_fallback", "english") == "world");
		REQUIRE(rawrbox::I18N::find("pack_fallback", "english") == "world");
		REQUIRE(rawrbox::I18N::get("pack_fallback", "missing") == "$I18N KEY 'missing' NOT FOUND$");

		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
		REQUIRE(rawrbox::I18N::get("pack_fallback", "translated") == "hello");
	}

	SECTION("rawrbox::I18N::getLanguages") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));

		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_langs", "pt-BR", {{"name", "Gato"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_langs", "en", {{"name", "Cat"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_langs", "es", {{"name", "Gato"}}));

		REQUIRE(rawrbox::I18N::getLanguages("pack_langs") == std::vector<std::string>{"en", "es", "pt-BR"});
		REQUIRE(rawrbox::I18N::getLanguages("pack_none") == std::vector<std::string>{});
	}

	SECTION("rawrbox::I18N::find in one language") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));

		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_findin", "en", {{"name", "Cat"}, {"count", "{} cats"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_findin", "pt-BR", {{"name", "Gato"}}));

		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("pt-BR"));

		REQUIRE(rawrbox::I18N::find("pack_findin", "name", "en") == "Cat");
		REQUIRE(rawrbox::I18N::find("pack_findin", "name", "pt-BR") == "Gato");
		REQUIRE_FALSE(rawrbox::I18N::find("pack_findin", "name", "es").has_value());
		REQUIRE_FALSE(rawrbox::I18N::find("pack_findin", "missing", "en").has_value());
		REQUIRE_FALSE(rawrbox::I18N::find("pack_none", "name", "en").has_value());

		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
	}

	SECTION("rawrbox::I18N::find") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_find", "en", {{"count", "{} cats"}, {"plain", "cats"}}));

		REQUIRE(rawrbox::I18N::find("pack_find", "plain") == "cats");
		REQUIRE(rawrbox::I18N::find("pack_find", "count", std::vector<std::string>{"3"}) == "3 cats");
		REQUIRE_FALSE(rawrbox::I18N::find("pack_find", "missing").has_value());
		REQUIRE_FALSE(rawrbox::I18N::find("pack_none", "plain").has_value());
	}

	SECTION("rawrbox::I18N::parseKey") {
		REQUIRE(rawrbox::I18N::parseKey("#menu.food")->key == "menu.food");
		REQUIRE(rawrbox::I18N::parseKey("#menu.food")->id.empty());
		REQUIRE(rawrbox::I18N::parseKey("#coremod:menu.food")->id == "coremod");
		REQUIRE(rawrbox::I18N::parseKey("#coremod:menu.food")->key == "menu.food");
		REQUIRE(rawrbox::I18N::parseKey("#c++:menu.food")->id == "c++");
		REQUIRE(rawrbox::I18N::parseKey("#c++:menu.food")->key == "menu.food");
		REQUIRE(rawrbox::I18N::parseKey("#test-mod:menu.food")->id == "test-mod");
		REQUIRE(rawrbox::I18N::parseKey("#coremod:menu.sub-key")->key == "menu.sub-key");

		REQUIRE_FALSE(rawrbox::I18N::parseKey("menu.food").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#c++").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#/textures/a.png").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#two words").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#:key").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#id:").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#a:b:c").has_value());
		REQUIRE_FALSE(rawrbox::I18N::parseKey("#c++:a:b").has_value());
	}

	SECTION("rawrbox::I18N::resolve") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_a", "en", {{"name", "Cat"}, {"count", "{} cats"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("pack_b", "en", {{"name", "Dog"}}));
		REQUIRE_NOTHROW(rawrbox::I18N::addToLanguagePack("c++", "en", {{"name", "Engine"}}));

		REQUIRE(rawrbox::I18N::resolve("plain text", "pack_a") == "plain text");
		REQUIRE(rawrbox::I18N::resolve("#name", "pack_a") == "Cat");
		REQUIRE(rawrbox::I18N::resolve("#pack_b:name", "pack_a") == "Dog");
		REQUIRE(rawrbox::I18N::resolve("#c++:name", "pack_a") == "Engine");
		REQUIRE(rawrbox::I18N::resolve("#count", "pack_a", {"2"}) == "2 cats");
		REQUIRE(rawrbox::I18N::resolve("#missing", "pack_a") == "$I18N KEY 'missing' NOT FOUND$");
	}

	SECTION("rawrbox::I18N::loadLanguagePack") {
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));

		const std::string folder = "./rawrbox-tests-i18n";
		std::filesystem::create_directories(folder + "/nested");
		std::ofstream(folder + "/en.json", std::ios::binary | std::ios::trunc) << R"({"hello": "world"})";
		std::ofstream(folder + "/pt-BR.json", std::ios::binary | std::ios::trunc) << R"({"hello": "mundo"})";
		std::ofstream(folder + "/nested/en.json", std::ios::binary | std::ios::trunc) << R"({"deep": "value"})";

		rawrbox::I18N::loadLanguagePack("pack_files", folder);

		REQUIRE(rawrbox::I18N::get("pack_files", "hello") == "world");
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("pt-BR"));
		REQUIRE(rawrbox::I18N::get("pack_files", "hello") == "mundo");
		REQUIRE_NOTHROW(rawrbox::I18N::setLanguage("en"));
		REQUIRE(rawrbox::I18N::get("pack_files", "deep") == "$I18N KEY 'deep' NOT FOUND$");
		REQUIRE(rawrbox::I18N::getLanguages("pack_files") == std::vector<std::string>{"en", "pt-BR"});

		std::filesystem::remove_all(folder);
	}
}