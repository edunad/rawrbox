#include <rawrbox/render/text/markdown.hpp>

namespace rawrbox {
	// PROTECTED ---
	rawrbox::Font* Markdown::getFont(rawrbox::MarkdownFont font) const {
		switch (font) {
			case rawrbox::MarkdownFont::BOLD:
				return this->fontBold != nullptr ? this->fontBold : this->fontRegular;
			case rawrbox::MarkdownFont::ITALIC:
				return this->fontItalic != nullptr ? this->fontItalic : this->fontRegular;
			default:
				return this->fontRegular;
		}
	}
	// -------------

	// PUBLIC ---
	void Markdown::parse(const std::string& text, rawrbox::Colorf defaultColor) {
		const size_t start = this->_elements.size();
		rawrbox::MarkdownParser::parse(text, defaultColor);

		for (size_t i = start; i < this->_elements.size(); i++) {
			rawrbox::MarkdownElement& elm = this->_elements[i];

			if (elm.type == rawrbox::MarkdownType::NEW_LINE) {
				elm.size.y = this->fontRegular->getLineHeight();
				continue;
			}

			elm.size = this->getFont(elm.font)->getStringSize(elm.text);
		}
	}

	void Markdown::render(rawrbox::Stencil& stencil, const rawrbox::Vector2f pos) {
		rawrbox::Vector2f curpos = pos;
		for (const rawrbox::MarkdownElement& elm : this->_elements) {
			if (elm.type == rawrbox::MarkdownType::NEW_LINE) {
				curpos.y += elm.size.y;
				curpos.x = pos.x;
				continue;
			}

			const rawrbox::Font* font = this->getFont(elm.font);
			if (elm.type == rawrbox::MarkdownType::CORRUPT) {
				std::string corrupted = this->corrupt(elm.text);
				rawrbox::Vector2f midpos = curpos;

				midpos.x += elm.size.x / 2 - font->getStringSize(corrupted).x / 2;
				stencil.drawText(*font, corrupted, midpos, elm.color, rawrbox::Alignment::Left);
			} else {
				stencil.drawText(*font, elm.text, curpos, elm.color, rawrbox::Alignment::Left);
			}

			curpos.x += elm.size.x;
		}
	}
	// -------------
} // namespace rawrbox