#include <rawrbox/utils/string.hpp>

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

TEST_CASE("StrUtils should behave as expected", "[rawrbox::StrUtils]") {
	SECTION("rawrbox::StrUtils::toLower") {
		REQUIRE(rawrbox::StrUtils::toLower("AvI STOP PLayING BAD GAmES") == "avi stop playing bad games");
	}

	SECTION("rawrbox::StrUtils::toUpper") {
		REQUIRE(rawrbox::StrUtils::toUpper("AvI STOP PLayING BAD GAmES") == "AVI STOP PLAYING BAD GAMES");
	}

	SECTION("rawrbox::StrUtils::truncate") {
		REQUIRE(rawrbox::StrUtils::truncate("AvI STOP PLayING BAD GAmES", 8) == "AvI STOP...");
		REQUIRE(rawrbox::StrUtils::truncate("AvI STOP PLayING BAD GAmES", 100) == "AvI STOP PLayING BAD GAmES");
	}

	SECTION("rawrbox::StrUtils::isNumeric") {
		REQUIRE(rawrbox::StrUtils::isNumeric("A3B4") == false);
	}

	SECTION("rawrbox::StrUtils::extractNumbers") {
		REQUIRE(rawrbox::StrUtils::extractNumbers("A3B4") == "34");
	}

	SECTION("rawrbox::StrUtils::replace") {
		REQUIRE(rawrbox::StrUtils::replace("AVI STOP PLAYING BAD GAMES", "AVI", "BROM") == "BROM STOP PLAYING BAD GAMES");
		REQUIRE(rawrbox::StrUtils::replace("AVI STOP PLAYING BAD GAMES", "NYA", "BROM") == "AVI STOP PLAYING BAD GAMES");
		REQUIRE(rawrbox::StrUtils::replace("a\\b\\c", "\\", "/") == "a/b\\c");
	}

	SECTION("rawrbox::StrUtils::replaceAll") {
		REQUIRE(rawrbox::StrUtils::replaceAll("a\\b\\c", "\\", "/") == "a/b/c");
		REQUIRE(rawrbox::StrUtils::replaceAll("aaa", "a", "aa") == "aaaaaa");
		REQUIRE(rawrbox::StrUtils::replaceAll("../../x", "../", "") == "x");
		REQUIRE(rawrbox::StrUtils::replaceAll("abc", "", "x") == "abc");
		REQUIRE(rawrbox::StrUtils::replaceAll("", "a", "b").empty());
	}

	SECTION("rawrbox::StrUtils::split") {
		std::vector<std::string> spl = rawrbox::StrUtils::split("a||bC||C", "||");
		std::vector<std::string> spl2 = rawrbox::StrUtils::split("a|bC|C", '|');
		std::vector<std::string> spl3 = rawrbox::StrUtils::split("abc", "|");

		REQUIRE(spl[0] == "a");
		REQUIRE(spl[1] == "bC");
		REQUIRE(spl[2] == "C");

		REQUIRE(spl2[0] == "a");
		REQUIRE(spl2[1] == "bC");
		REQUIRE(spl2[2] == "C");

		REQUIRE(spl3[0] == "abc");
	}
}

TEST_CASE("StringHash should behave as expected", "[rawrbox::StringHash]") {
	SECTION("rawrbox::StringHash") {
		const std::string text = "avi";
		REQUIRE(rawrbox::StringHash{}(text) == rawrbox::StringHash{}(std::string_view("avi")));
		REQUIRE(rawrbox::StringHash{}("avi") == rawrbox::StringHash{}(text));

		std::unordered_map<std::string, int, rawrbox::StringHash, std::equal_to<>> games = {};
		games.emplace("bad", 1);

		REQUIRE(games.find(std::string_view("bad")) != games.end());
		REQUIRE(games.find(std::string_view("good")) == games.end());
	}
}