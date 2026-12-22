#pragma once

#include <rawrbox/utils/logger.hpp>
#include <rawrbox/utils/settings.hpp>

#include <glaze/glaze.hpp>
#include <magic_enum/magic_enum.hpp>

namespace rawrbox {
	template <typename T>
	concept hasJSONVersion = requires(T t) { t.VERSION; };

	template <typename T>
		requires(hasJSONVersion<T> && glz::write_supported<T, glz::JSON> && glz::read_supported<T, glz::JSON>)
	class Settings {
	protected:
		T _settings = {};

		// LOGGER ------
		std::unique_ptr<rawrbox::Logger> _logger = std::make_unique<rawrbox::Logger>("RawrBox-Settings");
		// -------------

		virtual void parse() {
			T defaults = {};

			this->_settings.VERSION = defaults.VERSION; // For settings version comparison
			this->save();
		}

	public:
		Settings() = default;
		Settings(const Settings&) = delete;
		Settings(Settings&&) = delete;
		Settings& operator=(const Settings&) = delete;
		Settings& operator=(Settings&&) = delete;
		virtual ~Settings() = default;

		virtual void load(const std::string& rawData) {
			if (!rawData.empty()) {
				glz::error_ctx err = glz::read<glz::opts{.comments = 1U, .error_on_unknown_keys = 0U, .skip_null_members = 1U, .error_on_missing_keys = 0U}>(this->_settings, rawData);
				if (err != glz::error_code::none) RAWRBOX_CRITICAL("Failed to load settings ──> {}", magic_enum::enum_name(err.ec));
			} else {
				this->_settings = {};
			}

			this->parse();
		}

		virtual void load() {
			std::filesystem::path filePath = this->getFileName();

			if (std::filesystem::exists(this->getFileName())) {
				glz::error_ctx err = glz::read_file_json<glz::opts{.comments = 1U, .error_on_unknown_keys = 0U, .skip_null_members = 1U, .error_on_missing_keys = 0U}>(this->_settings, filePath.generic_string(), std::string{});
				if (err != glz::error_code::none) RAWRBOX_CRITICAL("Failed to load '{}' ──> {}", filePath.generic_string(), magic_enum::enum_name(err.ec));
			} else {
				this->_settings = {};
			}

			this->parse();
		}

		virtual void save() {
			std::string fileName = this->getFileName().generic_string();
			glz::error_ctx ec = glz::write_file_json<glz::opts{.comments = 1U, .prettify = 1U}>(this->_settings, fileName, std::string{});
			if (ec != glz::error_code::none) RAWRBOX_CRITICAL("Failed to save settings '{}'", fileName);
		}

		[[nodiscard]] virtual std::filesystem::path getFileName() const {
			throw std::runtime_error("Implement getFileName");
		}

		[[nodiscard]] virtual T& getSettings() {
			return this->_settings;
		}
	};
} // namespace rawrbox
