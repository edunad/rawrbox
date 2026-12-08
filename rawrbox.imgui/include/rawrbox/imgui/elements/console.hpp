#pragma once

#include <rawrbox/math/vector2.hpp>
#include <rawrbox/render/text/markdown.hpp>
#include <rawrbox/utils/console.hpp>

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct ImFont;
struct ImDrawList;
struct ImGuiInputTextCallbackData;

namespace rawrbox {
	class IMGUIConsole {
		std::string _input = {};
		rawrbox::Console* _console = nullptr;

		std::unique_ptr<rawrbox::Markdown> _md = nullptr;

		std::vector<std::string> _commandHistory = {};
		std::vector<std::string> _commandHelp = {};
		std::vector<rawrbox::ConsoleEntry> _entries = {};

		size_t _lastCmdIndex = 0;
		size_t _helpOffset = 0;

		float _textPadding = 2;
		float _mouseScrollY = 0;
		float _maxYOffset = 0;

		bool _autoScroll = true;
		std::atomic<bool> _isDirty = true;

		// IMGUI ----
		ImFont* _fontRegular = nullptr;
		ImFont* _fontBold = nullptr;
		float _fontSize = 0;

		std::string _windowName;
		std::string _hint;

		rawrbox::Vector2 _pos = {};
		rawrbox::Vector2 _size = {};

		size_t _onPrintId = 0;

		bool _visible = false;
		bool _focusInput = false;
		bool _inputActive = false; // focused() || hovering()
		// ----------

		virtual void updateEntries();
		virtual void drawPrimitives(ImDrawList& drawList, const std::vector<rawrbox::ConsoleEntry>& entries);
		virtual void drawText(ImDrawList& drawList, const std::vector<rawrbox::ConsoleEntry>& entries);

		// INPUT ----
		virtual void drawInput();
		virtual void setText(ImGuiInputTextCallbackData& data, const std::string& text, bool preventEvent = false);

		virtual void onKey(ImGuiInputTextCallbackData& data, uint32_t key);
		virtual void onTextUpdate(const std::string& text);
		virtual void onEnter();

		static int onInputCallback(ImGuiInputTextCallbackData* data);
		// ----------

		// MARKDOWN ----
		virtual void drawMarkdown(ImDrawList& drawList, const rawrbox::Vector2& pos);
		[[nodiscard]] virtual ImFont* getFont(rawrbox::MarkdownFont font) const;
		// ----------

	public:
		static constexpr float FONT_SIZE = 11.F;
		static constexpr float INPUT_HEIGHT = 18.F;

		std::function<bool(uint32_t)> filterChar = nullptr;

		explicit IMGUIConsole(rawrbox::Console& console);
		IMGUIConsole(const IMGUIConsole&) = delete;
		IMGUIConsole(IMGUIConsole&&) = delete;
		IMGUIConsole& operator=(const IMGUIConsole&) = delete;
		IMGUIConsole& operator=(IMGUIConsole&&) = delete;
		virtual ~IMGUIConsole();

		virtual void draw();

		virtual void setPos(const rawrbox::Vector2& pos);
		[[nodiscard]] virtual const rawrbox::Vector2& getPos() const;

		virtual void setSize(const rawrbox::Vector2& size);
		[[nodiscard]] virtual const rawrbox::Vector2& getSize() const;

		virtual void setVisible(bool visible);
		[[nodiscard]] virtual bool visible() const;

		// FOCUS ------
		[[nodiscard]] virtual bool lockKeyboard() const;
		[[nodiscard]] virtual bool lockScroll() const;
		// --

		virtual void mouseScroll(const rawrbox::Vector2i& mousePos, const rawrbox::Vector2i& offset);
	};
} // namespace rawrbox