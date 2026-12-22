#pragma once

#include <rawrbox/math/color.hpp>
#include <rawrbox/math/vector2.hpp>

#include <random>
#include <string>
#include <vector>

namespace rawrbox {
	enum class MarkdownType {
		NONE = 0,
		CORRUPT,
		TEXT,
		NEW_LINE,
	};

	enum class MarkdownFont {
		REGULAR = 0,
		BOLD,
		ITALIC
	};

	struct MarkdownElement {
		rawrbox::MarkdownType type = rawrbox::MarkdownType::NONE;
		rawrbox::MarkdownFont font = rawrbox::MarkdownFont::REGULAR;

		std::string text;
		rawrbox::Vector2f size = {};

		rawrbox::Colorf defaultColor = {};
		rawrbox::Colorf color = {};
	};

	// markdown parser: \n, **bold**, *italic*, ~corrupt~, [#RRGGBB(AA)]color[/]
	class MarkdownParser {
	protected:
		std::random_device _prng;

		rawrbox::MarkdownElement _currentStyle;
		std::vector<rawrbox::MarkdownElement> _elements;

		void parseChunk(const std::string& text);
		void pushTextSoFar(const std::string& text, size_t& textStart, size_t endPos);

		// UTILS ----
		[[nodiscard]] static bool isHexString(const std::string& str);
		[[nodiscard]] static std::vector<float> hexToBytes(const std::string& hex);
		// ----------

	public:
		MarkdownParser() = default;
		MarkdownParser(const MarkdownParser&) = delete;
		MarkdownParser(MarkdownParser&&) = delete;
		MarkdownParser& operator=(const MarkdownParser&) = delete;
		MarkdownParser& operator=(MarkdownParser&&) = delete;
		virtual ~MarkdownParser() = default;

		virtual void clear();
		virtual void parse(const std::string& text, rawrbox::Colorf defaultColor = rawrbox::Colors::White());

		[[nodiscard]] virtual const std::vector<rawrbox::MarkdownElement>& getElements() const;
		[[nodiscard]] virtual std::string corrupt(const std::string& text);
	};
} // namespace rawrbox