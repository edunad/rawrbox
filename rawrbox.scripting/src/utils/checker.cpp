#include <rawrbox/scripting/utils/checker.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <BS_thread_pool.hpp>

#include <Luau/BuiltinDefinitions.h>
#include <Luau/Config.h>
#include <Luau/ConfigResolver.h>
#include <Luau/Frontend.h>
#include <fmt/format.h>
#include <fmt/ranges.h>

#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <unordered_map>
#include <utility>

namespace rawrbox {
#ifdef _DEBUG
	constexpr size_t CHECK_THREADS = 2;
#else
	constexpr size_t CHECK_THREADS = 8;
#endif

	// PROTECTED ---
	struct LuaChecker::VFSFiles : Luau::FileResolver {
		std::optional<Luau::SourceCode> readSource(const Luau::ModuleName& name) override {
			if (!rawrbox::VFS::contains(name)) return std::nullopt;
			return Luau::SourceCode{.source = rawrbox::LuaChecker::readText(name), .type = Luau::SourceCode::Module};
		}
	};

	struct LuaChecker::FolderConfig : Luau::ConfigResolver {
		mutable std::unordered_map<std::string, Luau::Config> cache = {};
		mutable std::vector<std::string> errors = {};

		const Luau::Config& getConfig(const Luau::ModuleName& name, const Luau::TypeCheckLimits& /*limits*/) const override {
			return this->folder(std::filesystem::path(name).parent_path());
		}

		const Luau::Config& folder(const std::filesystem::path& path) const {
			const std::string key = path.generic_string();
			if (const auto& fnd = this->cache.find(key); fnd != this->cache.end()) return fnd->second;

			const bool root = path.empty() || path == path.parent_path();
			Luau::Config config = root ? Luau::Config{} : this->folder(path.parent_path());

			const std::string luaurc = fmt::format("{}/.luaurc", key);
			if (!root && rawrbox::VFS::contains(luaurc)) {
				if (std::optional<std::string> error = Luau::parseConfig(rawrbox::LuaChecker::readText(luaurc), config); error.has_value()) this->errors.push_back(fmt::format("{}: {}", luaurc, error.value()));
			}

			return this->cache.emplace(key, std::move(config)).first->second;
		}
	};

	std::string LuaChecker::readText(const std::filesystem::path& path) {
		const std::vector<uint8_t> bytes = rawrbox::VFS::read(path);
		return {bytes.begin(), bytes.end()};
	}

	std::string LuaChecker::problem(const std::string& file, const Luau::Location& location, std::string_view kind, std::string_view message) {
		return fmt::format("{}:{}:{}: {}: {}", file, location.begin.line + 1, location.begin.column + 1, kind, message);
	}

	std::vector<std::string> LuaChecker::errors(const std::string& name) const {
		const Luau::CheckResult checked = this->_frontend->check(name);

		std::vector<std::string> errors = std::exchange(static_cast<FolderConfig*>(this->_config.get())->errors, {});
		for (const Luau::TypeError& error : checked.errors) {
			const char* kind = Luau::get_if<Luau::SyntaxError>(&error.data) != nullptr ? "SyntaxError" : "TypeError";
			errors.push_back(this->problem(name, error.location, kind, Luau::toString(error, {.fileResolver = this->_files.get()})));
		}

		for (const Luau::LintWarning& lint : checked.lintResult.errors) {
			errors.push_back(this->problem(name, lint.location, Luau::LintWarning::getName(lint.code), lint.text));
		}

		for (const Luau::LintWarning& lint : checked.lintResult.warnings) {
			this->_logger->warn("{}", this->problem(name, lint.location, Luau::LintWarning::getName(lint.code), lint.text));
		}

		for (const std::string& error : errors) {
			this->_logger->error("{}", error);
		}

		return errors;
	}
	// -------------

	LuaChecker::LuaChecker(const std::vector<std::filesystem::path>& definitions) : _files(std::make_unique<VFSFiles>()), _config(std::make_unique<FolderConfig>()) {
		Luau::FrontendOptions options = {};
		options.runLintChecks = true;

		this->_frontend = std::make_unique<Luau::Frontend>(Luau::SolverMode::New, this->_files.get(), this->_config.get(), options);

		Luau::GlobalTypes& globals = this->_frontend->globals;
		Luau::registerBuiltinGlobals(*this->_frontend, globals);

		for (const std::filesystem::path& path : definitions) {
			const std::string file = path.generic_string();
			if (!rawrbox::VFS::contains(path)) throw std::runtime_error(fmt::format("Definition file '{}' not found", file));

			const Luau::LoadDefinitionFileResult loaded = this->_frontend->loadDefinitionFile(globals, globals.globalScope, this->readText(path), fmt::format("@{}", path.filename().generic_string()), false);
			if (loaded.success) continue;

			std::vector<std::string> errors = {};
			for (const Luau::ParseError& error : loaded.parseResult.errors) {
				errors.push_back(this->problem(file, error.getLocation(), "SyntaxError", error.getMessage()));
			}

			if (loaded.module != nullptr) {
				for (const Luau::TypeError& error : loaded.module->errors) {
					errors.push_back(this->problem(file, error.location, "TypeError", Luau::toString(error)));
				}
			}

			throw std::runtime_error(fmt::format("Failed to load definition file '{}'\n{}", file, fmt::join(errors, "\n")));
		}

		Luau::freeze(globals.globalTypes);
	}

	LuaChecker::~LuaChecker() = default;

	std::vector<std::string> LuaChecker::check(const std::filesystem::path& file) const {
		const std::string name = file.lexically_normal().generic_string();
		if (!rawrbox::VFS::contains(name)) {
			std::string error = fmt::format("{}: file not found", name);
			this->_logger->error("{}", error);
			return {error};
		}

		this->_frontend->markDirty(name);
		return this->errors(name);
	}

	std::vector<std::string> LuaChecker::checkFolder(const std::filesystem::path& folder) const {
		std::vector<std::filesystem::path> files = rawrbox::VFS::list(folder, true);
		std::erase_if(files, [](const std::filesystem::path& path) {
			const std::string name = path.generic_string();
			return !(name.ends_with(".lua") || name.ends_with(".luau")) || name.ends_with(".d.luau");
		});

		std::ranges::sort(files);

		std::vector<std::string> names = {};
		names.reserve(files.size());
		for (const std::filesystem::path& file : files) {
			names.push_back(file.lexically_normal().generic_string());
			this->_frontend->markDirty(names.back());
		}

		// Check all files at once ---
		BS::thread_pool<> pool(CHECK_THREADS);

		this->_frontend->queueModuleCheck(names);
		this->_frontend->checkQueuedModules(std::nullopt, [&pool](std::vector<std::function<void()>> tasks) {
			for (std::function<void()>& task : tasks) {
				pool.detach_task(std::move(task));
			}
		});
		// -------------

		std::vector<std::string> err = {};
		for (const std::string& name : names) {
			std::ranges::move(this->errors(name), std::back_inserter(err));
		}

		return err;
	}
} // namespace rawrbox