
#include <rawrbox/engine/static.hpp>
#include <rawrbox/render/resources/texture.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/resources/manager.hpp>
#include <rawrbox/ui/elements/console.hpp>
#include <rawrbox/utils/keys.hpp>
#include <rawrbox/utils/string.hpp>

namespace rawrbox {
	UIConsole::UIConsole(rawrbox::UIRoot* root, rawrbox::Console& console) : rawrbox::UIContainer(root), _console(&console) {
		if (this->_console == nullptr) RAWRBOX_CRITICAL("Invalid console reference");

		this->_overlay = rawrbox::RESOURCES::getFile<rawrbox::ResourceTexture>("./assets/textures/ui/overlay/overlay.png")->get();

		this->_md = std::make_unique<rawrbox::Markdown>();
		this->_md->fontRegular = rawrbox::DEBUG_FONT_REGULAR;
		this->_md->fontBold = rawrbox::DEBUG_FONT_BOLD;

		// SETUP UI ---
		const rawrbox::Vector2f& size = this->getSize();
		this->_input = this->createChild<rawrbox::UIInput>();
		this->_input->setFont(rawrbox::DEBUG_FONT_REGULAR);
		this->_input->setSize({size.x, 18});
		this->_input->setPos({0, size.y - 18});
		this->_input->setBackgroundColor(rawrbox::Colors::White());
		this->_input->setColor(rawrbox::Colors::Black());
		this->_input->setPadding(2);

		this->_input->onKey += [this](uint32_t key) {
			// TAB TO CYCLE HELP
			if (key == KEY_TAB) {
				if (this->_commandHelp.empty()) return;
				this->_input->setText(this->_commandHelp[this->_helpOffset], true, true);

				if (this->_helpOffset + 1 >= this->_commandHelp.size()) {
					this->_helpOffset = 0;
				} else {
					this->_helpOffset++;
				}

			} else {
				// Command history
				if (this->_commandHistory.empty()) return;

				if (key == KEY_UP) {
					this->_input->setText(this->_commandHistory[this->_lastCmdIndex], true);
					if (this->_lastCmdIndex > 0) this->_lastCmdIndex--;
				} else if (key == KEY_DOWN) {
					if (this->_lastCmdIndex < this->_commandHistory.size() - 1) {
						this->_lastCmdIndex++;
						this->_input->setText(this->_commandHistory[this->_lastCmdIndex], true);
					} else {
						this->_input->clear();
					}
				} else {
					this->_lastCmdIndex = this->_commandHistory.size() - 1;
				}
			}
		};

		this->_input->onTextUpdate += [this]() {
			const std::string& text = this->_input->getText();
			this->_commandHelp.clear();

			if (!text.empty()) {
				std::vector<std::string> commands = this->_console->getCommandStr();
				for (std::string& cmd : commands) {
					if (cmd.find(text) == std::string::npos) continue;
					if (this->_commandHelp.size() > 6) break;

					this->_commandHelp.push_back(cmd);
				}
			}

			this->_helpOffset = 0;
			this->_input->setHints(this->_commandHelp);
		};

		this->_input->onEnter += [this]() {
			const std::string& text = this->_input->getText();

			if (!text.empty()) {
				// Print the executed command
				this->_console->printExecuteCommand(rawrbox::StrUtils::split(text, ' '));

				// Only add to the history if different from last command
				if (this->_commandHistory.empty() || this->_commandHistory.back() != text) {
					this->_commandHistory.push_back(text);
				}

				this->_lastCmdIndex = this->_commandHistory.size() - 1;
			}

			this->_input->clear();
		};

		this->_console->onPrint += [this]() {
			// on print re-create all entries due appending / resizing
			rawrbox::runOnRenderThread([this]() {
				this->_isDirty = true;
			});
		};

		this->updateEntries();
	}

	UIConsole::~UIConsole() {
		if (this->_console == nullptr) return;
		this->_console->onPrint.clear();
	}

	void UIConsole::setVisible(bool visible) {
		rawrbox::UIContainer::setVisible(visible);
		if (visible && this->_input != nullptr) {
			this->_input->focus();
		}
	}

	void UIConsole::setSize(const rawrbox::Vector2& size) {
		rawrbox::UIContainer::setSize(size);

		if (this->_input != nullptr) {
			this->_input->setSize({size.x, 18});
			this->_input->setPos({0, size.y - 18});
		}
	}

	bool UIConsole::lockKeyboard() const {
		return this->visible();
	}

	bool UIConsole::lockScroll() const {
		return this->visible();
	}

	void UIConsole::mouseScroll(const rawrbox::Vector2i& /*_mousePos*/, const rawrbox::Vector2i& offset) {
		if (offset.y == 0) return;

		float newVal = this->_mouseScrollY + static_cast<float>(offset.y) * 2;
		if (newVal > 0) newVal = 0;
		if (newVal < this->_maxYOffset) newVal = this->_maxYOffset;

		this->_mouseScrollY = newVal;
		this->_autoScroll = this->_mouseScrollY == this->_maxYOffset;
	}

	void UIConsole::updateEntries() {
		if (this->_console == nullptr) return;

		std::vector<rawrbox::ConsoleLog> logs = this->_console->getLogs();
		this->_entries.clear();

		for (rawrbox::ConsoleLog& log : logs) {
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
			};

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

	void UIConsole::drawPrimitives(rawrbox::Stencil& stencil, const std::vector<rawrbox::ConsoleEntry>& entries) {
		rawrbox::Vector2f size = this->getSize();
		float yPos = 0;

		// Draw top background
		stencil.drawBox({}, {size.x, size.y - this->_input->getSize().y}, rawrbox::Color::RGBHex(0x0c0c0c));

		for (const rawrbox::ConsoleEntry& log : entries) {
			float sizeY = log.height + this->_textPadding * 2;

			// skip out of view ones
			if (yPos + sizeY <= 0) {
				yPos += sizeY + 1; // + offset
				continue;
			}

			// Tag drawing
			if (!log.tag.empty()) {
				stencil.drawBox({0, this->_mouseScrollY + yPos}, {size.x, sizeY}, log.color * 0.5F);     // bg
				stencil.drawBox({0, this->_mouseScrollY + yPos}, {log.tagWidth + 10, sizeY}, log.color); // tag
			}

			yPos += sizeY + 1; // + offset
		}

		// Set the max Y
		this->_maxYOffset = -(yPos - size.y + 18); // + input
		if (this->_autoScroll) this->_mouseScrollY = this->_maxYOffset;
	}

	void UIConsole::drawText(rawrbox::Stencil& stencil, const std::vector<rawrbox::ConsoleEntry>& entries) {
		rawrbox::Vector2f size = this->getSize();
		float yPos = 0;

		for (const rawrbox::ConsoleEntry& log : entries) {
			float sizeY = log.height + this->_textPadding * 2;

			// skip out of view ones
			if (yPos + sizeY <= 0) {
				yPos += sizeY + 1; // + offset
				continue;
			}

			float offsetX = 0;

			// Tag drawing
			if (!log.tag.empty()) {
				stencil.drawText(*rawrbox::DEBUG_FONT_BOLD, log.tag, {this->_textPadding + 2.5F, this->_mouseScrollY + yPos + this->_textPadding}, log.colorTag);
				offsetX = log.tagWidth + 10 + this->_textPadding;
			}

			// Setup markdown
			this->_md->clear();
			this->_md->parse(log.msg, log.color);
			// --

			this->_md->render(stencil, {offsetX + this->_textPadding, this->_mouseScrollY + yPos + this->_textPadding});

			// Draw timestamp (+ padding)
			stencil.drawText(*rawrbox::DEBUG_FONT_REGULAR, log.timestamp, {size.x - 5, this->_mouseScrollY + yPos + this->_textPadding}, rawrbox::Color::RGBAHex(0xFFFFFF64), rawrbox::Alignment::Right);

			yPos += sizeY + 1; // + offset
		}
	}

	void UIConsole::draw(rawrbox::Stencil& stencil) {
		// if we had new entries, recalculate things
		if (this->_isDirty) {
			this->_isDirty = false;
			this->updateEntries();
		}

		// split draw calls up in 2, as text is a seperate draw call from drawing primitives
		this->drawPrimitives(stencil, this->_entries);
		this->drawText(stencil, this->_entries);
	}

	void UIConsole::afterDraw(rawrbox::Stencil& stencil) {
		if (this->_overlay == nullptr) return;

		const rawrbox::Vector2f& size = this->getSize();
		rawrbox::Vector2f overlaySize = this->_overlay->getSize().cast<float>() / 2.F;

		stencil.drawTexture({}, size, *this->_overlay, rawrbox::Color::RGBAHex(0xffffff01), {}, {size.x / overlaySize.x, size.y / overlaySize.y});
	}
} // namespace rawrbox
