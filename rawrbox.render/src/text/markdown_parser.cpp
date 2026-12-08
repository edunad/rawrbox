#include <rawrbox/render/text/markdown_parser.hpp>

#include <array>
#include <string_view>

namespace rawrbox {
	constexpr std::array<std::string_view, 21> MARKDOWN_CORRUPT_LETTERS = {"!", "\xC2\xA7", "$", "%", "/", "(", ")", "=", "?", "_", "<", ">", "^", "\xC2\xB0", "*", "#", "-", ":", ";", "~", "\xC3\x98"};

	// PROTECTED ---
	void MarkdownParser::pushTextSoFar(const std::string& text, size_t& textStart, size_t endPos) {
		rawrbox::MarkdownElement elm = this->_currentStyle;

		if (text.empty() && elm.type == rawrbox::MarkdownType::TEXT) {
			textStart = endPos + 1;
			return;
		}

		elm.text = {text.begin() + textStart, text.begin() + endPos};
		this->_elements.push_back(elm);

		textStart = endPos + 1;
	}

	void MarkdownParser::parseChunk(const std::string& text) {
		size_t textStart = 0;

		for (size_t i = 0; i < text.size(); i++) {
			if (i > 0 && text[i] == '\\') continue;

			if (text[i] == '\n') {
				if (i > 0) this->pushTextSoFar(text, textStart, i);
				textStart = i + 1;

				rawrbox::MarkdownElement elm;
				elm.type = rawrbox::MarkdownType::NEW_LINE;
				this->_elements.push_back(elm);

				continue;
			}

			if (text[i] == '*') {
				if (i > 0) this->pushTextSoFar(text, textStart, i);

				bool bold = false;
				if (i + 1 < text.size() && text[i + 1] == '*') {
					bold = true;
					i++;
				}

				textStart = i + 1;

				const size_t endPos = text.find(bold ? "**" : "*", i + 1);
				if (endPos == std::string::npos) continue;

				const rawrbox::MarkdownFont old = this->_currentStyle.font;

				this->_currentStyle.font = bold ? rawrbox::MarkdownFont::BOLD : rawrbox::MarkdownFont::ITALIC;
				this->parseChunk({text.begin() + textStart, text.begin() + endPos});
				this->_currentStyle.font = old;

				i = endPos + 1;
				if (bold) i++;

				textStart = i;
				continue;
			}

			// corrupt
			if (text[i] == '~') {
				if (i > 0) this->pushTextSoFar(text, textStart, i);
				textStart = i + 1;

				const size_t endPos = text.find('~', i + 1);
				if (endPos == std::string::npos) continue;

				const rawrbox::MarkdownType old = this->_currentStyle.type;

				this->_currentStyle.type = rawrbox::MarkdownType::CORRUPT;
				this->parseChunk({text.begin() + textStart, text.begin() + endPos});
				this->_currentStyle.type = old;

				i = endPos;
				textStart = i + 1;
				continue;
			}

			// color [#324234][/]
			if (text[i] == '[') {
				if (i > 0) this->pushTextSoFar(text, textStart, i);

				const size_t endPos = text.find(']', i + 1);
				if (endPos == std::string::npos) continue; // []

				std::string colorStr = {text.begin() + i + 1, text.begin() + endPos};
				if (colorStr.empty()) continue;

				if (colorStr.front() != '#' && colorStr != "/") continue;

				if (colorStr == "/") {
					this->_currentStyle.color = this->_currentStyle.defaultColor;

					// advance in our string
					i = endPos;
					textStart = i + 1;

					continue;
				}

				colorStr = colorStr.substr(1);
				if (!this->isHexString(colorStr)) {
					continue;
				}

				if (colorStr.size() % 2 == 1) continue;
				if (colorStr.size() > 8) continue;

				const std::vector<float> parts = this->hexToBytes(colorStr);
				if (parts.size() < 3) continue;

				this->_currentStyle.color = {
				    parts[0] / 255.0F,
				    parts[1] / 255.0F,
				    parts[2] / 255.0F,
				    parts.size() > 3 ? (parts[3] / 255.0F) : 1.0F,
				};

				i = endPos;
				textStart = i + 1;
				continue;
			}
		}

		this->pushTextSoFar(text, textStart, text.size());
	}

	// UTILS ----
	bool MarkdownParser::isHexString(const std::string& str) {
		return str.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
	}

	std::vector<float> MarkdownParser::hexToBytes(const std::string& hex) {
		std::vector<float> bytes;

		for (size_t i = 0; i < hex.size(); i += 2) {
			bytes.push_back(static_cast<float>(
			    std::stol(hex.substr(i, 2), nullptr, 16)));
		}

		return bytes;
	}
	// ----------
	// -------------

	// PUBLIC ---
	void MarkdownParser::clear() {
		this->_elements.clear();
	}

	void MarkdownParser::parse(const std::string& text, rawrbox::Colorf defaultColor) {
		// default style
		this->_currentStyle.type = rawrbox::MarkdownType::TEXT;
		this->_currentStyle.font = rawrbox::MarkdownFont::REGULAR;

		this->_currentStyle.defaultColor = defaultColor;
		this->_currentStyle.color = defaultColor;

		// begin the madness
		this->parseChunk(text);
	}

	const std::vector<rawrbox::MarkdownElement>& MarkdownParser::getElements() const {
		return this->_elements;
	}

	std::string MarkdownParser::corrupt(const std::string& text) {
		std::string corrupted = {};

		std::uniform_int_distribution<size_t> dist(0, MARKDOWN_CORRUPT_LETTERS.size() - 1);
		for (size_t i = 0; i < text.size(); i++) {
			corrupted += MARKDOWN_CORRUPT_LETTERS[dist(this->_prng)];
		}

		return corrupted;
	}
	// -------------
} // namespace rawrbox