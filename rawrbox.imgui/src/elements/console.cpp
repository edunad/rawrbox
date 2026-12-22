#include <rawrbox/imgui/elements/console.hpp>
#include <rawrbox/imgui/manager.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/utils/keys.hpp>
#include <rawrbox/utils/logger.hpp>
#include <rawrbox/utils/string.hpp>

#include <fmt/format.h>
#include <fmt/ranges.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <cfloat>

namespace rawrbox {
	IMGUIConsole::IMGUIConsole(rawrbox::Console& console) : _console(&console) {
		if (ImGui::GetCurrentContext() == nullptr) RAWRBOX_CRITICAL("IMGUIManager not initialized");
		this->_windowName = fmt::format("##rawrbox_console_{}", fmt::ptr(this));

		if (rawrbox::DEBUG_FONT_REGULAR == nullptr || rawrbox::DEBUG_FONT_BOLD == nullptr) RAWRBOX_CRITICAL("Renderer not initialized, missing debug fonts");

		this->_fontRegular = rawrbox::IMGUIManager::loadFont("./assets/fonts/SourceCodePro-Regular.ttf", this->FONT_SIZE);
		this->_fontBold = rawrbox::IMGUIManager::loadFont("./assets/fonts/SourceCodePro-Bold.ttf", this->FONT_SIZE);
		this->_fontSize = this->_fontRegular != nullptr ? this->_fontRegular->LegacySize : this->FONT_SIZE;

		this->_md = std::make_unique<rawrbox::Markdown>();
		this->_md->fontRegular = rawrbox::DEBUG_FONT_REGULAR;
		this->_md->fontBold = rawrbox::DEBUG_FONT_BOLD;

		this->_onPrintId = this->_console->onPrint += [this]() {
			this->_isDirty = true;
		};
	}

	IMGUIConsole::~IMGUIConsole() {
		if (this->_console == nullptr) return;
		this->_console->onPrint -= this->_onPrintId;
	}

	void IMGUIConsole::setVisible(bool visible) {
		this->_visible = visible;
		if (visible) this->_focusInput = true;
	}

	bool IMGUIConsole::visible() const { return this->_visible; }

	void IMGUIConsole::setPos(const rawrbox::Vector2& pos) { this->_pos = pos; }
	const rawrbox::Vector2& IMGUIConsole::getPos() const { return this->_pos; }

	void IMGUIConsole::setSize(const rawrbox::Vector2& size) { this->_size = size; }
	const rawrbox::Vector2& IMGUIConsole::getSize() const { return this->_size; }

	bool IMGUIConsole::lockKeyboard() const {
		return this->visible();
	}

	bool IMGUIConsole::lockScroll() const {
		return this->visible();
	}

	void IMGUIConsole::mouseScroll(const rawrbox::Vector2i& /*_mousePos*/, const rawrbox::Vector2i& offset) {
		if (offset.y == 0) return;

		float newVal = this->_mouseScrollY + (static_cast<float>(offset.y) * 2);
		if (newVal > 0) newVal = 0;
		if (newVal < this->_maxYOffset) newVal = this->_maxYOffset;

		this->_mouseScrollY = newVal;
		this->_autoScroll = this->_mouseScrollY == this->_maxYOffset;
	}

	void IMGUIConsole::updateEntries() {
		if (this->_console == nullptr) return;

		const std::vector<rawrbox::ConsoleLog> logs = this->_console->getLogs();
		this->_entries.clear();

		for (const rawrbox::ConsoleLog& log : logs) {
			rawrbox::ConsoleEntry entry;

			entry.msg = log.log;
			entry.timestamp = log.timestamp;
			entry.type = log.type;
			entry.colorTag = rawrbox::Color::RGBAHex(0x000000A4);
			entry.color = rawrbox::Color::RGBHex(0x8465ec);
			entry.height = rawrbox::DEBUG_FONT_REGULAR->getStringSize(log.log).y;

			switch (log.type) {
				case rawrbox::PrintType::EXECUTE:
					entry.color = rawrbox::Color::RGBHex(0xffd5c8);
					break;
				case rawrbox::PrintType::WARNING:
					entry.tag = "WARNING";
					entry.color = rawrbox::Color::RGBHex(0xffb879);
					break;
				case rawrbox::PrintType::ERR:
					entry.tag = "ERROR";
					entry.color = rawrbox::Color::RGBHex(0xcc425e);
					break;
				case rawrbox::PrintType::ECHO:
					entry.tag = "ECHO";
					entry.color = rawrbox::Color::RGBHex(0xB33771);
					break;
				default:
					entry.tag = "LOG";
					break;
			}

			entry.tagWidth = rawrbox::DEBUG_FONT_BOLD->getStringSize(entry.tag).x;

			// Merge logs
			if (!this->_entries.empty() && this->_entries.back().type == log.type) {
				this->_entries.back().msg += "\n" + log.log;
				this->_entries.back().height += rawrbox::DEBUG_FONT_BOLD->getStringSize(log.log).y;
			} else {
				this->_entries.push_back(entry);
			}
		}
	}

	void IMGUIConsole::drawPrimitives(ImDrawList& drawList, const std::vector<rawrbox::ConsoleEntry>& entries) {
		const rawrbox::Vector2& pos = this->_pos;
		const rawrbox::Vector2& size = this->_size;
		float yPos = 0;

		// Top background
		drawList.AddRectFilled({pos.x, pos.y}, {pos.x + size.x, pos.y + size.y - this->INPUT_HEIGHT}, IM_COL32(0x0c, 0x0c, 0x0c, 0xFF));

		for (const rawrbox::ConsoleEntry& log : entries) {
			const float sizeY = log.height + (this->_textPadding * 2);

			// skip out of view ones
			if (yPos + sizeY <= 0) {
				yPos += sizeY + 1; // + offset
				continue;
			}

			// Tag
			if (!log.tag.empty()) {
				const rawrbox::Colorf bgColor = log.color * 0.5F;
				const float y = pos.y + this->_mouseScrollY + yPos;

				drawList.AddRectFilled({pos.x, y}, {pos.x + size.x, y + sizeY}, ImGui::ColorConvertFloat4ToU32({bgColor.r, bgColor.g, bgColor.b, bgColor.a}));                    // bg
				drawList.AddRectFilled({pos.x, y}, {pos.x + log.tagWidth + 10, y + sizeY}, ImGui::ColorConvertFloat4ToU32({log.color.r, log.color.g, log.color.b, log.color.a})); // tag
			}

			yPos += sizeY + 1; // + offset
		}

		// Set the max Y
		this->_maxYOffset = -(yPos - size.y + this->INPUT_HEIGHT); // + input
		if (this->_autoScroll) this->_mouseScrollY = this->_maxYOffset;
	}

	void IMGUIConsole::drawText(ImDrawList& drawList, const std::vector<rawrbox::ConsoleEntry>& entries) {
		const rawrbox::Vector2& pos = this->_pos;
		const rawrbox::Vector2& size = this->_size;
		float yPos = 0;

		ImFont* fontRegular = this->getFont(rawrbox::MarkdownFont::REGULAR);
		ImFont* fontBold = this->getFont(rawrbox::MarkdownFont::BOLD);

		for (const rawrbox::ConsoleEntry& log : entries) {
			const float sizeY = log.height + (this->_textPadding * 2);

			// out of view
			if (yPos + sizeY <= 0) {
				yPos += sizeY + 1; // + offset
				continue;
			}

			const float y = pos.y + this->_mouseScrollY + yPos;
			float offsetX = 0;

			// Tag
			if (!log.tag.empty()) {
				drawList.AddText(fontBold, this->_fontSize, {pos.x + this->_textPadding + 2.5F, y + this->_textPadding}, ImGui::ColorConvertFloat4ToU32({log.colorTag.r, log.colorTag.g, log.colorTag.b, log.colorTag.a}), log.tag.c_str());
				offsetX = log.tagWidth + 10 + this->_textPadding;
			}

			// Setup markdown
			this->_md->clear();
			this->_md->parse(log.msg, log.color);
			// --

			this->drawMarkdown(drawList, {pos.x + offsetX + this->_textPadding, y + this->_textPadding});

			// Draw timestamp (+ padding)
			const float timestampWidth = rawrbox::DEBUG_FONT_REGULAR->getStringSize(log.timestamp).x;
			drawList.AddText(fontRegular, this->_fontSize, {pos.x + size.x - 5 - timestampWidth, y + this->_textPadding}, IM_COL32(0xFF, 0xFF, 0xFF, 0x64), log.timestamp.c_str());

			yPos += sizeY + 1; // + offset
		}
	}

	void IMGUIConsole::draw() {
		if (!this->_visible) return;
		if (this->_isDirty.exchange(false)) this->updateEntries();

		constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground;

		ImGui::SetNextWindowPos({this->_pos.x, this->_pos.y}, ImGuiCond_Always);
		ImGui::SetNextWindowSize({this->_size.x, this->_size.y}, ImGuiCond_Always);

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.F, 0.F});
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.F);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.F);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.F, 0.F});

		if (ImGui::Begin(this->_windowName.c_str(), nullptr, flags)) {
			ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow()); // Always on top

			const ImVec2 logMin = {this->_pos.x, this->_pos.y};
			const ImVec2 logMax = {this->_pos.x + this->_size.x, this->_pos.y + this->_size.y - this->INPUT_HEIGHT};

			const ImGuiIO& io = ImGui::GetIO();
			if (io.MouseWheel != 0.F && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(logMin, logMax)) {
				this->mouseScroll({static_cast<int>(io.MousePos.x - logMin.x), static_cast<int>(io.MousePos.y - logMin.y)}, {0, static_cast<int>(io.MouseWheel * 10.F)});
			}

			ImDrawList* drawList = ImGui::GetWindowDrawList();
			drawList->PushClipRect(logMin, logMax, true);

			this->drawPrimitives(*drawList, this->_entries);
			this->drawText(*drawList, this->_entries);

			drawList->PopClipRect();

			ImGui::SetCursorPos({0.F, this->_size.y - this->INPUT_HEIGHT});
			this->drawInput();
		}

		ImGui::End();
		ImGui::PopStyleVar(4);
	}

	// INPUT ----
	void IMGUIConsole::drawInput() {
		constexpr ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_EscapeClearsAll | ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackEdit | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackCharFilter;

		ImGui::PushFont(this->_fontRegular, this->_fontSize);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {2.F, (this->INPUT_HEIGHT - this->_fontSize) / 2.F});
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.F);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.F);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, this->_inputActive ? ImVec4(0.9F, 0.9F, 0.9F, 0.9F) : ImVec4(1.F, 1.F, 1.F, 1.F));
		ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0x00, 0x00, 0x00, 0xFF));
		ImGui::PushStyleColor(ImGuiCol_InputTextCursor, IM_COL32(0x00, 0x00, 0x00, 0xFF));

		if (this->_focusInput) {
			this->_focusInput = false;
			ImGui::SetKeyboardFocusHere();
		}

		ImGui::SetNextItemWidth(this->_size.x);
		if (ImGui::InputText("##input", this->_input.data(), this->_input.capacity() + 1, flags, &IMGUIConsole::onInputCallback, this)) {
			this->onEnter();
			ImGui::SetKeyboardFocusHere(-1);
		}

		this->_inputActive = ImGui::IsItemActive() || ImGui::IsItemHovered();

		// borders + hints
		const ImVec2 inputMin = ImGui::GetItemRectMin();
		const ImVec2 inputMax = ImGui::GetItemRectMax();
		ImDrawList* drawList = ImGui::GetWindowDrawList();

		drawList->AddRectFilled({inputMin.x, inputMin.y + 2}, {inputMin.x + 2, inputMax.y - 2}, ImGui::ColorConvertFloat4ToU32({0.5F, 0.5F, 0.5F, 0.5F}));
		drawList->AddRectFilled(inputMin, {inputMax.x, inputMin.y + 2}, ImGui::ColorConvertFloat4ToU32({0.5F, 0.5F, 0.5F, 0.5F}));

		if (!this->_hint.empty()) {
			const rawrbox::Vector2f hintSize = rawrbox::DEBUG_FONT_REGULAR->getStringSize(this->_hint);
			drawList->AddText(this->getFont(rawrbox::MarkdownFont::REGULAR), this->_fontSize, {inputMax.x - hintSize.x, inputMin.y + ((this->INPUT_HEIGHT - hintSize.y) / 2.F) + 0.5F}, IM_COL32(0x00, 0x00, 0x00, 0xA4), this->_hint.c_str());
		}

		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar(3);
		ImGui::PopFont();
	}

	void IMGUIConsole::setText(ImGuiInputTextCallbackData& data, const std::string& text, bool preventEvent) {
		data.DeleteChars(0, data.BufTextLen);
		data.InsertChars(0, text.data(), text.data() + text.size());

		if (!preventEvent) this->onTextUpdate(text);
	}

	void IMGUIConsole::onKey(ImGuiInputTextCallbackData& data, uint32_t key) {
		// TAB TO CYCLE HELP
		if (key == KEY_TAB) {
			if (this->_commandHelp.empty()) return;
			this->setText(data, this->_commandHelp[this->_helpOffset], true);

			if (this->_helpOffset + 1 >= this->_commandHelp.size()) {
				this->_helpOffset = 0;
			} else {
				this->_helpOffset++;
			}

		} else {
			// Command history
			if (this->_commandHistory.empty()) return;

			if (key == KEY_UP) {
				this->setText(data, this->_commandHistory[this->_lastCmdIndex]);
				if (this->_lastCmdIndex > 0) this->_lastCmdIndex--;
			} else if (key == KEY_DOWN) {
				if (this->_lastCmdIndex < this->_commandHistory.size() - 1) {
					this->_lastCmdIndex++;
					this->setText(data, this->_commandHistory[this->_lastCmdIndex]);
				} else {
					this->setText(data, "");
				}
			} else {
				this->_lastCmdIndex = this->_commandHistory.size() - 1;
			}
		}
	}

	void IMGUIConsole::onTextUpdate(const std::string& text) {
		this->_commandHelp.clear();

		if (!text.empty()) {
			const std::vector<std::string> commands = this->_console->getCommandStr();
			for (const std::string& cmd : commands) {
				if (!cmd.contains(text)) continue;
				if (this->_commandHelp.size() > 6) break;

				this->_commandHelp.push_back(cmd);
			}
		}

		this->_helpOffset = 0;
		this->_hint = fmt::format("{}", fmt::join(this->_commandHelp, ", "));
	}

	void IMGUIConsole::onEnter() {
		const std::string& text = this->_input;

		if (!text.empty()) {
			this->_console->printExecuteCommand(rawrbox::StrUtils::split(text, ' '));
			if (this->_commandHistory.empty() || this->_commandHistory.back() != text) {
				this->_commandHistory.push_back(text);
			}

			this->_lastCmdIndex = this->_commandHistory.size() - 1;
		}

		this->_input.clear();
		this->onTextUpdate(this->_input);
	}

	int IMGUIConsole::onInputCallback(ImGuiInputTextCallbackData* data) {
		rawrbox::IMGUIConsole* console = static_cast<rawrbox::IMGUIConsole*>(data->UserData);

		switch (data->EventFlag) {
			case ImGuiInputTextFlags_CallbackResize:
				console->_input.resize(static_cast<size_t>(data->BufTextLen));
				data->Buf = console->_input.data();
				return 0;
			case ImGuiInputTextFlags_CallbackCharFilter:
				if (data->EventChar == KEY_GRAVE_ACCENT) return 1; // Ignore `, it's used to open stuff (same as UIInput)
				if (console->filterChar != nullptr && console->filterChar(data->EventChar)) return 1;
				return 0;
			case ImGuiInputTextFlags_CallbackCompletion:
				console->onKey(*data, KEY_TAB);
				return 0;
			case ImGuiInputTextFlags_CallbackHistory:
				console->onKey(*data, data->EventKey == ImGuiKey_UpArrow ? KEY_UP : KEY_DOWN);
				return 0;
			case ImGuiInputTextFlags_CallbackEdit:
				console->onTextUpdate({data->Buf, static_cast<size_t>(data->BufTextLen)});

				if (ImGui::IsKeyPressed(ImGuiKey_Backspace) || ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Escape)) return 0;
				console->onKey(*data, static_cast<uint32_t>(KEY_UNKNOWN));
				return 0;
			default:
				return 0;
		}
	}
	// ----------

	// MARKDOWN ----
	void IMGUIConsole::drawMarkdown(ImDrawList& drawList, const rawrbox::Vector2& pos) {
		rawrbox::Vector2 curpos = pos;

		for (const rawrbox::MarkdownElement& elm : this->_md->getElements()) {
			if (elm.type == rawrbox::MarkdownType::NEW_LINE) {
				curpos.y += elm.size.y;
				curpos.x = pos.x;
				continue;
			}

			ImFont* font = this->getFont(elm.font);
			const ImU32 color = ImGui::ColorConvertFloat4ToU32({elm.color.r, elm.color.g, elm.color.b, elm.color.a});

			if (elm.type == rawrbox::MarkdownType::CORRUPT) {
				const std::string corrupted = this->_md->corrupt(elm.text);
				const float corruptedWidth = font->CalcTextSizeA(this->_fontSize, FLT_MAX, 0.F, corrupted.c_str()).x;

				drawList.AddText(font, this->_fontSize, {curpos.x + (elm.size.x / 2) - (corruptedWidth / 2), curpos.y}, color, corrupted.c_str());
			} else {
				drawList.AddText(font, this->_fontSize, {curpos.x, curpos.y}, color, elm.text.c_str());
			}

			curpos.x += elm.size.x;
		}
	}

	ImFont* IMGUIConsole::getFont(rawrbox::MarkdownFont font) const {
		ImFont* found = this->_fontRegular;
		if (font == rawrbox::MarkdownFont::BOLD && this->_fontBold != nullptr) found = this->_fontBold;

		return found != nullptr ? found : ImGui::GetFont();
	}
	// ----------
} // namespace rawrbox