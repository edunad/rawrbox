
#include <rawrbox/render/resources/font.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/render/stencil.hpp>
#include <rawrbox/render/text/font.hpp>
#include <rawrbox/resources/manager.hpp>
#include <rawrbox/ui/elements/input.hpp>
#include <rawrbox/utils/keys.hpp>
#include <rawrbox/utils/string.hpp>

#include <clip.h>
#include <fmt/ranges.h>

namespace rawrbox {
	// INTERNAL ---
	void UIInput::genFill() {
		this->_fillText = "";
		if (this->_fillTextPattern.empty()) return;

		const rawrbox::Vector2f& size = this->getSize();
		float x = this->_textSize.x;

		while (true) {
			x += this->_fillSizeChar.x;
			if (x >= size.x) break;
			this->_fillText += this->_fillTextPattern;
		}
	}

	void UIInput::combo_paste() {
		if (this->_readOnly || this->_font == nullptr) return;

		std::string paste_text;
		clip::get_text(paste_text);

		if (this->_numeric) paste_text = rawrbox::StrUtils::extractNumbers(paste_text);
		if (paste_text.empty()) return;

		const size_t bytePos = rawrbox::Font::getByteCount(this->getText(), this->_charXPos);

		// add the result UTF8 to our buffer
		std::string curStr = this->getText();

		this->setText(curStr.insert(bytePos, paste_text));
		this->_charXPos += rawrbox::Font::getCharacterCount(paste_text);

		// be sure the font contains the letters typed
		this->_font->addChars(paste_text);
	}

	void UIInput::combo_backspace(uint32_t mods) {
		if (this->_readOnly) return;

		std::string text = this->getText();
		if (text.empty() || this->_charXPos == 0) return;

		// If pressing ctrl we're removing text in chunks rather than per letter
		if ((mods & KEY_MODIFIER_CTRL) != 0) {
			size_t bytePos = rawrbox::Font::getByteCount(text, this->_charXPos);
			std::string tmp = text.substr(0, bytePos);

			size_t found = tmp.find_last_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"); // TODO: SUPPORT UTF8
			if (found == std::string::npos) {
				size_t erasePos = rawrbox::Font::getByteCount(text, this->_charXPos);
				text.erase(text.begin(), text.begin() + erasePos);
				this->_charXPos = 0;
			} else {
				size_t foundPos = rawrbox::Font::getByteCount(text, this->_charXPos - 1);
				if (found == foundPos) found--;

				size_t oldChars = rawrbox::Font::getCharacterCount(text);
				text.erase(text.begin() + found + 1, text.begin() + rawrbox::Font::getByteCount(text, this->_charXPos));
				this->_charXPos -= oldChars - rawrbox::Font::getCharacterCount(text);
			}
		} else {
			size_t fromPos = rawrbox::Font::getByteCount(text, this->_charXPos - 1);
			size_t toPos = rawrbox::Font::getByteCount(text, this->_charXPos);

			text.erase(text.begin() + fromPos, text.begin() + toPos);
			this->moveCharet(false);
		}

		this->setText(text);
	}

	void UIInput::combo_delete(uint32_t mods) {
		if (this->_readOnly) return;

		std::string text = this->getText();
		if (text.empty() || this->_charXPos == rawrbox::Font::getCharacterCount(text)) return;

		// If pressing ctrl we're removing text in chunks rather than per letter
		if ((mods & KEY_MODIFIER_CTRL) != 0) {
			size_t offset = rawrbox::Font::getByteCount(text, this->_charXPos);
			auto start = text.begin() + offset;

			size_t found = text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ", offset); // TODO: SUPPORT UTF8
			if (found == std::string::npos) {
				text.erase(start, text.end());
			} else {
				if (found == this->_charXPos) found++;
				text.erase(start, text.begin() + found);
			}
		} else {
			size_t fromPos = rawrbox::Font::getByteCount(text, this->_charXPos);
			size_t toPos = rawrbox::Font::getByteCount(text, this->_charXPos + 1);

			text.erase(text.begin() + fromPos, text.begin() + toPos);
		}

		this->setText(text);
	}

	void UIInput::moveCharet(bool forward) {
		if (this->_readOnly) return;
		int xPos = static_cast<int>(this->_charXPos);
		int charCount = static_cast<int>(rawrbox::Font::getCharacterCount(this->_text));
		int p = std::clamp<int>(forward ? xPos + 1 : xPos - 1, 0, charCount);

		this->_charXPos = static_cast<size_t>(p);
	}
	// -----

	UIInput::UIInput(rawrbox::UIRoot* root) : rawrbox::UIContainer(root), _font(rawrbox::DEBUG_FONT_REGULAR) {
		this->_charSize = this->_font->getStringSize("W");
		this->_textSize.y = this->_charSize.y;
	}

	// UTILS ----
	void UIInput::setHints(const std::vector<std::string>& hints) {
		this->_hint = fmt::format("{}", fmt::join(hints, ", "));
	}

	void UIInput::setText(const std::string& text, bool updateCharet, bool preventEvent) {
		if (this->_font == nullptr) return;

		if (this->_limit > 0 && rawrbox::Font::getCharacterCount(text) > this->_limit) {
			this->_text = text.substr(0, rawrbox::Font::getByteCount(text, this->_limit));
		} else {
			this->_text = text;
		}

		this->_textSize = this->_font->getStringSize(this->_text);
		if (this->_text.empty()) {
			this->_textSize.y = this->_charSize.y; // Prevent setting y to 0
		} else if (updateCharet) {
			this->_charXPos = static_cast<int>(rawrbox::Font::getCharacterCount(this->_text)); // Set at the end
		}

		if (!preventEvent) this->onTextUpdate();
		this->genFill();
	}

	const std::string& UIInput::getText() const { return this->_text; }

	void UIInput::setPlaceholder(const std::string& text) { this->_placeholder = text; }
	const std::string& UIInput::getPlaceholder() const { return this->_placeholder; }

	void UIInput::setLimit(uint32_t limit) { this->_limit = limit; }
	uint32_t UIInput::getLimit() const { return this->_limit; }

	void UIInput::setFill(const std::string& fill) {
		if (this->_font == nullptr) return;

		this->_fillTextPattern = fill;
		this->_fillSizeChar = this->_font->getStringSize(fill);

		this->genFill();
	}

	void UIInput::setNumericOnly(bool numeric) { this->_numeric = numeric; }
	bool UIInput::getNumericOnly() const { return this->_numeric; }

	void UIInput::setReadOnly(bool read) { this->_readOnly = read; }
	bool UIInput::getReadOnly() const { return this->_readOnly; }

	void UIInput::setPadding(float padding) { this->_padding = padding; }
	float UIInput::getPadding() const { return this->_padding; }

	void UIInput::setColor(const rawrbox::Color& col) { this->_textColor = col; }
	const rawrbox::Color& UIInput::getColor() const { return this->_textColor; }

	void UIInput::setBorderSize(float size) { this->_borderSize = size; }
	void UIInput::setBorderColor(const rawrbox::Color& col) { this->_border = col; }
	const rawrbox::Color& UIInput::getBorderColor() const { return this->_border; }

	void UIInput::setBackgroundColor(const rawrbox::Color& col) { this->_backgroundColor = col; }
	const rawrbox::Color& UIInput::getBackgroundColor() const { return this->_backgroundColor; }

	void UIInput::setFont(const std::filesystem::path& font, uint16_t size) {
		this->_font = rawrbox::RESOURCES::getFile<rawrbox::ResourceFont>(font)->getSize(size);

		this->_charSize = this->_font->getStringSize("W");              // Tallest character possible, usually it's W
		if (this->_text.empty()) this->_textSize.y = this->_charSize.y; // Prevent setting y to 0
	}

	void UIInput::setFont(rawrbox::Font* font) {
		if (font == nullptr) throw std::runtime_error("[RawrBox-UI] Invalid font");

		this->_font = font;
		this->_charSize = font->getStringSize("W");                     // Tallest character possible, usually it's W
		if (this->_text.empty()) this->_textSize.y = this->_charSize.y; // Prevent setting y to 0
	}

	rawrbox::Font* UIInput::getFont() const { return this->_font; }

	size_t UIInput::size() const { return this->_text.size(); }
	bool UIInput::empty() const { return this->_text.empty(); }
	void UIInput::clear() {
		this->_charXPos = 0;
		this->setText("");
	}
	// ----------

	// INPUT ----
	void UIInput::mouseDown(const rawrbox::Vector2i& mousePos, uint32_t /*button*/, uint32_t /*mods*/) {
		if (this->_readOnly || this->_font == nullptr) return;

		const std::string& text = this->getText();
		size_t characterCount = rawrbox::Font::getCharacterCount(text);

		for (size_t i = 1; i < characterCount; i++) {
			rawrbox::Vector2f size = this->_font->getStringSize(text.substr(0, rawrbox::Font::getByteCount(text, i)));
			if (mousePos.x < size.x) {
				this->_charXPos = i - 1;
				return;
			}
		}

		this->_charXPos = characterCount;
	}

	void UIInput::keyChar(uint32_t key) {
		if (this->_readOnly || this->_font == nullptr || key == KEY_GRAVE_ACCENT) return; // Ignore `, it's used to open stuff, why would you use this
		if (this->_numeric && ((key < KEY_0 || key > KEY_9) && (key < KEY_KP_0 || key > KEY_KP_9))) return;

		// check if we're going past our limit
		if (this->_limit > 0 && rawrbox::Font::getCharacterCount(this->_text) + 1 > this->_limit) return;

		// convert input key to UTF8
		wchar_t letter = static_cast<wchar_t>(key);
		std::wstring wstr;
		wstr += letter;

		std::string utf8 = rawrbox::Font::toUTF8(wstr);

		// insert our new uf8 letter into our existing utf8 string
		std::string oldtext = this->_text;
		size_t bytePos = rawrbox::Font::getByteCount(oldtext, this->_charXPos);

		this->setText(oldtext.insert(bytePos, utf8));
		this->moveCharet(true);

		// be sure the font contains the letters typed
		this->_font->addChars(utf8);
	}

	void UIInput::key(uint32_t key, uint32_t /*scancode*/, uint32_t action, uint32_t mods) {
		if (this->_readOnly || action == KEY_ACTION_UP) return;

		if (key == KEY_V && (mods & KEY_MODIFIER_CTRL) != 0) {
			this->combo_paste();
			return;
		} // ctrl V

		if (key == KEY_ENTER || key == KEY_KP_ENTER) {
			this->onEnter();
			return;
		}

		if (key == KEY_ESCAPE) {
			this->clear();
			return;
		}

		if (key == KEY_BACKSPACE) {
			this->combo_backspace(mods);
			return;
		}

		if (key == KEY_DELETE) {
			this->combo_delete(mods);
			return;
		}

		if (key == KEY_HOME) {
			this->_charXPos = 0;
		}

		if (key == KEY_END) {
			this->_charXPos = static_cast<int>(rawrbox::Font::getCharacterCount(this->getText()));
		}

		if (key == KEY_RIGHT) {
			this->moveCharet(true);
			return;
		}
		if (key == KEY_LEFT) {
			this->moveCharet(false);
			return;
		}

		this->onKey(key);
	}
	// ----------

	// FOCUS HANDLE --
	bool UIInput::lockKeyboard() const {
		return !this->_readOnly; // Prevent player movement while focused
	}
	// ---

	// DRAW ----
	bool UIInput::clipOverflow() const { return true; }
	void UIInput::draw(rawrbox::Stencil& stencil) {
		if (this->_font == nullptr) return;

		const std::string& text = this->getText();
		const rawrbox::Vector2f& size = this->getSize();

		stencil.drawBox({}, size, !(this->focused() || this->hovering()) || this->_readOnly ? this->getBackgroundColor() : this->getBackgroundColor() * 0.9F);
		stencil.drawBox({0, 2}, {2, size.y - 2}, this->getBackgroundColor() * 0.5F);
		stencil.drawBox({0, 0}, {size.x, 2}, this->getBackgroundColor() * 0.5F);

		rawrbox::Vector2f pos = rawrbox::Vector2f(this->_padding, (size.y - this->_textSize.y) / 2 + this->_offsetY);

		const float offset = this->_textSize.x + this->_charSize.x + this->_padding;
		if (offset > size.x) pos.x -= offset - size.x;

		if ((time(nullptr) % 2) == 0 && this->focused() && !this->_readOnly) {
			const rawrbox::Vector2f charPos = this->_font->getStringSize(text.substr(0, rawrbox::Font::getByteCount(text, this->_charXPos)));
			stencil.drawBox({this->_padding + charPos.x + pos.x, 2}, {1, size.y - 4}, this->getColor());
		}

		if (!this->_hint.empty()) {
			stencil.drawText(*this->_font, this->_hint, {size.x, pos.y}, rawrbox::Color::RGBAHex(0x000000A4), rawrbox::Alignment::Right);
		}

		if (text.empty() && !this->_readOnly) {
			stencil.drawText(*this->_font, this->_placeholder, pos, this->getColor() * 0.5F);
		} else {
			stencil.drawText(*this->_font, text, pos, this->_readOnly ? this->getColor() * 0.65F : this->getColor());
		}

		if (!this->_fillText.empty()) {
			stencil.drawText(*this->_font, this->_fillText, {pos.x + this->_textSize.x, pos.y}, this->getColor() * 0.2F);
		}

		// Border
		stencil.pushOutline({this->_borderSize});
		stencil.drawBox({}, size, this->getBorderColor());
		stencil.popOutline();
	}
	// ----------
} // namespace rawrbox