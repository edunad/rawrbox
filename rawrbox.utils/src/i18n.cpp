
#include <rawrbox/utils/i18n.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <glaze/glaze.hpp>

#include <fmt/args.h>
#include <fmt/printf.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ranges>

namespace rawrbox {
	// PRIVATE ----
	std::unordered_map<std::string, rawrbox::Language> I18N::_packs = {};
	std::string I18N::_language = "en"; // Default is ENGLISH

	// LOGGER ------
	std::unique_ptr<rawrbox::Logger> I18N::_logger = std::make_unique<rawrbox::Logger>("RawrBox-I18N");
	// -------------
	// ---------------

	void I18N::initialize() {
		I18N::loadLanguagePack("c++", "./i18n");
	}

	void I18N::addToLanguagePack(const std::string& id, const std::string& lang, const rawrbox::Translation& translation) {
		std::unordered_map<std::string, std::string>& language = I18N::_packs[id][lang];
		for (const std::pair<const std::string, std::string>& entry : translation) {
			language.insert_or_assign(entry.first, entry.second);
		}
	}

	void I18N::loadLanguagePack(const std::string& id, const std::filesystem::path& path) {
		I18N::_logger->info("Loading i18n for id {}", fmt::styled(id, fmt::fg(fmt::color::coral)));

		for (const std::filesystem::path& filePath : rawrbox::VFS::list(path)) {
			std::string fileCleanName = filePath.stem().string();

			const std::vector<uint8_t> data = rawrbox::VFS::read(filePath);
			std::string langRawStr(data.begin(), data.end());
			if (langRawStr.empty()) continue;

			try {
				rawrbox::Translation tr = {};
				if (glz::read_json(tr, langRawStr) != glz::error_code::none) RAWRBOX_CRITICAL("Invalid JSON file");

				I18N::addToLanguagePack(id, fileCleanName, tr);
				I18N::_logger->info("- '{}' language", fileCleanName);
			} catch (...) {
				I18N::_logger->warn("Invalid JSON file: {}", filePath.generic_string());
			}
		}
	}

	void I18N::setLanguage(const std::string& language) {
		I18N::_language = language;
	}

	const std::string& I18N::getLanguage() {
		return I18N::_language;
	}

	const rawrbox::Language* I18N::findPack(const std::string& id) {
		const auto& pack = I18N::_packs.find(id);
		if (pack == I18N::_packs.end()) return nullptr;

		return &pack->second;
	}

	std::optional<std::string> I18N::findKey(const rawrbox::Language& pack, const std::string& key) {
		const auto& language = pack.find(I18N::_language);
		if (language != pack.end()) {
			const auto& val = language->second.find(key);
			if (val != language->second.end()) return val->second;
		}

		const auto& fallback = pack.find("en");
		if (fallback != pack.end()) {
			const auto& val = fallback->second.find(key);
			if (val != fallback->second.end()) return val->second;
		}

		return std::nullopt;
	}

	std::string I18N::get(const std::string& id, const std::string& key) {
		const rawrbox::Language* pack = I18N::findPack(id);
		if (pack == nullptr) return fmt::format("$I18N FOR LANGUAGE '{}-{}' NOT FOUND$", id, I18N::_language);

		const std::optional<std::string> found = I18N::findKey(*pack, key);
		if (!found.has_value()) return fmt::format("$I18N KEY '{}' NOT FOUND$", key);

		return found.value();
	}

	std::string I18N::get(const std::string& id, const std::string& key, const std::vector<std::string>& values) {
		fmt::dynamic_format_arg_store<fmt::format_context> args;
		for (const std::string& str : values) {
			args.push_back(str);
		}

		return fmt::vformat(I18N::get(id, key), args);
	}

	std::optional<std::string> I18N::find(const std::string& id, const std::string& key) {
		const rawrbox::Language* pack = I18N::findPack(id);
		if (pack == nullptr) return std::nullopt;

		return I18N::findKey(*pack, key);
	}

	std::optional<std::string> I18N::find(const std::string& id, const std::string& key, const std::vector<std::string>& values) {
		const std::optional<std::string> text = I18N::find(id, key);
		if (!text.has_value()) return std::nullopt;

		fmt::dynamic_format_arg_store<fmt::format_context> args;
		for (const std::string& str : values) {
			args.push_back(str);
		}

		return fmt::vformat(text.value(), args);
	}

	std::optional<std::string> I18N::find(const std::string& id, const std::string& key, const std::string& lang) {
		const rawrbox::Language* pack = I18N::findPack(id);
		if (pack == nullptr) return std::nullopt;

		const auto& language = pack->find(lang);
		if (language == pack->end()) return std::nullopt;

		const auto& val = language->second.find(key);
		if (val == language->second.end()) return std::nullopt;

		return val->second;
	}

	std::vector<std::string> I18N::getLanguages(const std::string& id) {
		const rawrbox::Language* pack = I18N::findPack(id);
		if (pack == nullptr) return {};

		std::vector<std::string> languages = {};
		languages.reserve(pack->size());

		for (const std::string& key : *pack | std::views::keys) {
			languages.push_back(key);
		}

		std::ranges::sort(languages);
		return languages;
	}

	std::optional<rawrbox::I18NKey> I18N::parseKey(std::string_view text) {
		if (text.size() < 2 || text.front() != '#') return std::nullopt;

		const std::string_view body = text.substr(1);
		const size_t colon = body.find(':');
		if (colon != std::string_view::npos && (colon == 0 || colon == body.size() - 1)) return std::nullopt;

		const std::string_view id = colon == std::string_view::npos ? std::string_view() : body.substr(0, colon);
		const std::string_view key = colon == std::string_view::npos ? body : body.substr(colon + 1);

		const bool validId = std::ranges::all_of(id, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-' || c == '+'; });
		if (!validId) return std::nullopt;

		const bool validKey = std::ranges::all_of(key, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-'; });
		if (!validKey) return std::nullopt;

		if (colon == std::string_view::npos) return rawrbox::I18NKey{.key = body};
		return rawrbox::I18NKey{.id = id, .key = key};
	}

	std::string I18N::resolve(std::string_view text, std::string_view id, const std::vector<std::string>& values) {
		const std::optional<rawrbox::I18NKey> parsed = I18N::parseKey(text);
		if (!parsed.has_value()) return std::string(text);

		const std::string pack(parsed->id.empty() ? id : parsed->id);
		const std::string key(parsed->key);
		return values.empty() ? I18N::get(pack, key) : I18N::get(pack, key, values);
	}
} // namespace rawrbox