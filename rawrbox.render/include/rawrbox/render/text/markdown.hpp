#pragma once

#include <rawrbox/math/color.hpp>
#include <rawrbox/math/vector2.hpp>
#include <rawrbox/render/stencil.hpp>
#include <rawrbox/render/text/font.hpp>
#include <rawrbox/render/text/markdown_parser.hpp>

#include <string>

namespace rawrbox {
	class Markdown : public rawrbox::MarkdownParser {
	protected:
		[[nodiscard]] virtual rawrbox::Font* getFont(rawrbox::MarkdownFont font) const;

	public:
		rawrbox::Font* fontItalic = nullptr;
		rawrbox::Font* fontBold = nullptr;
		rawrbox::Font* fontRegular = nullptr;

		void parse(const std::string& text, rawrbox::Colorf defaultColor = rawrbox::Colors::White()) override;
		void render(rawrbox::Stencil& stencil, rawrbox::Vector2f pos);

	};
} // namespace rawrbox