#include <rawrbox/utils/console.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>

TEST_CASE("CONSOLE should behave as expected", "[rawrbox::CONSOLE]") {
	std::unique_ptr<rawrbox::Console> console = std::make_unique<rawrbox::Console>();
	bool OK = false;

	SECTION("rawrbox::commands") {
		REQUIRE(console->getCommands().size() == 4); // Default commands

		console->registerCommand(
		    "test", [](const std::vector<std::string>& /*args*/) { return std::make_pair<bool, std::string>(true, ""); }, "TEST DESCRIPTION", rawrbox::ConsoleFlags::CHEAT);

		REQUIRE(console->getCommands().size() == 5);
		REQUIRE(console->hasCommand("test") == true);
		REQUIRE(console->getCommands().at("test").cheat() == true);
		REQUIRE(console->getCommands().at("test").developer() == false);
		REQUIRE(console->getCommands().at("test").description == "TEST DESCRIPTION");

		REQUIRE(console->removeCommand("test") == true);
		REQUIRE(console->removeCommand("dfds") == false);
		REQUIRE(console->getCommands().size() == 4);

		console->registerCommand("var_test", OK, "TEST DESCRIPTION", rawrbox::ConsoleFlags::DEVELOPER);

		REQUIRE(console->getCommands().size() == 5);
		REQUIRE(console->hasCommand("var_test") == true);
		REQUIRE(OK == false);

		std::pair<bool, std::string> ex = console->executeCommand({"var_test", "true"});
		REQUIRE(ex.first == true);
		REQUIRE(ex.second.empty());
		REQUIRE(OK == true);

		REQUIRE(console->removeCommand("var_test") == true);
		REQUIRE(console->getCommands().size() == 4);
	}

	SECTION("rawrbox::print") {
		REQUIRE(console->getLogs().empty() == true);

		console->print("aaaaa");
		REQUIRE(console->getLogs().size() == 1);
		REQUIRE(console->getLogs()[0].log == "aaaaa");
		REQUIRE(console->getLogs()[0].type == rawrbox::PrintType::LOG);

		console->print("errrr", rawrbox::PrintType::ERR);
		REQUIRE(console->getLogs().size() == 2);
		REQUIRE(console->getLogs()[1].log == "errrr");
		REQUIRE(console->getLogs()[1].type == rawrbox::PrintType::ERR);

		console->clear();
		REQUIRE(console->getLogs().empty() == true);
	}

	SECTION("rawrbox::Console::executeLaunchArgs") {
		std::vector<std::vector<std::string>> received = {};
		console->registerCommand("record", [&received](const std::vector<std::string>& args) {
			received.push_back(args);
			return std::make_pair<bool, std::string>(true, "");
		});

		const std::vector<std::string> args = {"game.exe", "--test", "tests", "+record", "dev_maps", "default", "+", "+record"};
		REQUIRE(console->executeLaunchArgs(args) == 2);

		REQUIRE(received.size() == 2);
		REQUIRE(received[0] == std::vector<std::string>{"record", "dev_maps", "default"});
		REQUIRE(received[1] == std::vector<std::string>{"record"});

		REQUIRE(console->executeLaunchArgs({}) == 0);
	}

	SECTION("rawrbox::executeCommand") {
		REQUIRE(console->getLogs().empty() == true);

		std::pair<bool, std::string> ex = console->executeCommand({"echo"});

		REQUIRE(ex.first == false);
		REQUIRE(ex.second == "Missing argument");

		std::pair<bool, std::string> ex2 = console->executeCommand({"echo", "test"});
		REQUIRE(ex2.first == true);
		REQUIRE(ex2.second.empty());

		REQUIRE(console->getLogs().size() == 1);
		REQUIRE(console->getLogs()[0].log == "test");
		REQUIRE(console->getLogs()[0].type == rawrbox::PrintType::ECHO);

		console->clear();
		REQUIRE(console->getLogs().empty() == true);
	}
}
