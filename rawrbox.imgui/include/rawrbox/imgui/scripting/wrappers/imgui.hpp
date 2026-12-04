#pragma once

#include <rawrbox/math/color.hpp>
#include <rawrbox/math/vector2.hpp>
#include <rawrbox/render/textures/base.hpp>
#include <rawrbox/scripting/utils/lua.hpp>

#include <imgui.h>

#include <optional>
#include <string>
#include <tuple>

namespace rawrbox {
	class IMGUIWrapper {
	protected:
		static int resizeText(ImGuiInputTextCallbackData* data);

	public:
		// I18N ----
		[[nodiscard]] static std::string resolve(const std::string& label, lua_State* L);
		// ---------

		// WINDOWS ----
		static std::tuple<bool, std::optional<bool>> beginWindow(const std::string& name, std::optional<bool> open, std::optional<int> flags, lua_State* L);
		static void endWindow();
		static bool beginChild(const std::string& id, std::optional<rawrbox::Vector2f> size, std::optional<int> childFlags, std::optional<int> windowFlags);
		static void endChild();

		[[nodiscard]] static bool isWindowAppearing();
		[[nodiscard]] static bool isWindowHovered(std::optional<int> flags);
		[[nodiscard]] static bool isWindowFocused(std::optional<int> flags);
		[[nodiscard]] static rawrbox::Vector2f getWindowPos();
		[[nodiscard]] static rawrbox::Vector2f getWindowSize();
		[[nodiscard]] static rawrbox::Vector2f getContentRegionAvail();
		[[nodiscard]] static luabridge::LuaRef getMainViewport(lua_State* L);

		static void setNextWindowPos(const rawrbox::Vector2f& pos, std::optional<int> cond, std::optional<rawrbox::Vector2f> pivot);
		static void setNextWindowSize(const rawrbox::Vector2f& size, std::optional<int> cond);
		static void setNextWindowSizeConstraints(const rawrbox::Vector2f& min, const rawrbox::Vector2f& max);
		static void setNextWindowBgAlpha(float alpha);
		static void setNextWindowFocus();
		static void setWindowPos(const rawrbox::Vector2f& pos, std::optional<int> cond);
		static void setWindowSize(const rawrbox::Vector2f& size, std::optional<int> cond);

		[[nodiscard]] static float getScrollY();
		[[nodiscard]] static float getScrollMaxY();
		static void setScrollY(float scroll);
		static void setScrollHereY(std::optional<float> ratio);
		// ---------

		// STYLE ----
		static void pushStyleColor(int idx, const rawrbox::Colorf& color);
		static void popStyleColor(std::optional<int> count);
		static void pushStyleVar(int idx, const luabridge::LuaRef& value);
		static void popStyleVar(std::optional<int> count);
		[[nodiscard]] static rawrbox::Colorf getStyleColorVec4(int idx);

		static void pushItemWidth(float width);
		static void popItemWidth();
		static void setNextItemWidth(float width);
		[[nodiscard]] static float calcItemWidth();
		static void pushTextWrapPos(std::optional<float> pos);
		static void popTextWrapPos();
		// ---------

		// IDS ----
		static void pushID(const luabridge::LuaRef& id);
		static void popID();
		[[nodiscard]] static ImGuiID getID(const std::string& id);
		// ---------

		// LAYOUT ----
		static void separator();
		static void sameLine(std::optional<float> offset, std::optional<float> spacing);
		static void newLine();
		static void spacing();
		static void dummy(const rawrbox::Vector2f& size);
		static void indent(std::optional<float> width);
		static void unindent(std::optional<float> width);
		static void beginGroup();
		static void endGroup();
		static void alignTextToFramePadding();

		[[nodiscard]] static rawrbox::Vector2f getCursorPos();
		static void setCursorPos(const rawrbox::Vector2f& pos);
		[[nodiscard]] static rawrbox::Vector2f getCursorScreenPos();
		static void setCursorScreenPos(const rawrbox::Vector2f& pos);

		[[nodiscard]] static float getTextLineHeight();
		[[nodiscard]] static float getTextLineHeightWithSpacing();
		[[nodiscard]] static float getFrameHeight();
		[[nodiscard]] static float getFrameHeightWithSpacing();
		[[nodiscard]] static float getFontSize();
		[[nodiscard]] static rawrbox::Vector2f calcTextSize(const std::string& text, std::optional<bool> hideAfterDoubleHash, std::optional<float> wrapWidth, lua_State* L);
		// ---------

		// TEXT ----
		static void text(const std::string& text, lua_State* L);
		static void textColored(const rawrbox::Colorf& color, const std::string& text, lua_State* L);
		static void textDisabled(const std::string& text, lua_State* L);
		static void textWrapped(const std::string& text, lua_State* L);
		static void labelText(const std::string& label, const std::string& text, lua_State* L);
		static void bulletText(const std::string& text, lua_State* L);
		static void separatorText(const std::string& label, lua_State* L);
		// ---------

		// WIDGETS ----
		static bool button(const std::string& label, std::optional<rawrbox::Vector2f> size, lua_State* L);
		static bool smallButton(const std::string& label, lua_State* L);
		static bool invisibleButton(const std::string& id, const rawrbox::Vector2f& size, std::optional<int> flags);
		static bool imageButton(const std::string& id, rawrbox::TextureBase* texture, const rawrbox::Vector2f& size, std::optional<rawrbox::Vector2f> uv0, std::optional<rawrbox::Vector2f> uv1, std::optional<rawrbox::Colorf> background, std::optional<rawrbox::Colorf> tint);
		static void image(rawrbox::TextureBase* texture, const rawrbox::Vector2f& size, std::optional<rawrbox::Vector2f> uv0, std::optional<rawrbox::Vector2f> uv1);
		static std::tuple<bool, bool> checkbox(const std::string& label, bool value, lua_State* L);
		static bool radioButton(const std::string& label, bool active, lua_State* L);
		static void progressBar(float fraction, std::optional<rawrbox::Vector2f> size, std::optional<std::string> overlay, lua_State* L);
		static void bullet();
		static bool selectable(const std::string& label, std::optional<bool> selected, std::optional<int> flags, std::optional<rawrbox::Vector2f> size, lua_State* L);
		static bool colorButton(const std::string& id, const rawrbox::Colorf& color, std::optional<int> flags, std::optional<rawrbox::Vector2f> size);
		static bool beginCombo(const std::string& label, const std::string& preview, std::optional<int> flags, lua_State* L);
		static void endCombo();
		// ---------

		// INPUTS ----
		static std::tuple<bool, std::string> inputText(const std::string& label, const std::string& text, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, std::string> inputTextWithHint(const std::string& label, const std::string& hint, const std::string& text, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, std::string> inputTextMultiline(const std::string& label, const std::string& text, std::optional<rawrbox::Vector2f> size, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, int> inputInt(const std::string& label, int value, std::optional<int> step, std::optional<int> stepFast, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, float> inputFloat(const std::string& label, float value, std::optional<float> step, std::optional<float> stepFast, std::optional<std::string> format, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, int> sliderInt(const std::string& label, int value, int min, int max, std::optional<std::string> format, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, float> sliderFloat(const std::string& label, float value, float min, float max, std::optional<std::string> format, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, int> dragInt(const std::string& label, int value, std::optional<float> speed, std::optional<int> min, std::optional<int> max, std::optional<std::string> format, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, float> dragFloat(const std::string& label, float value, std::optional<float> speed, std::optional<float> min, std::optional<float> max, std::optional<std::string> format, std::optional<int> flags, lua_State* L);
		static std::tuple<bool, rawrbox::Colorf> colorEdit4(const std::string& label, const rawrbox::Colorf& color, std::optional<int> flags, lua_State* L);
		// ---------

		// TREES ----
		static bool treeNode(const std::string& label, std::optional<int> flags, lua_State* L);
		static void treePop();
		static bool collapsingHeader(const std::string& label, std::optional<int> flags, lua_State* L);
		static void setNextItemOpen(bool open, std::optional<int> cond);
		// ---------

		// TABLES ----
		static bool beginTable(const std::string& id, int columns, std::optional<int> flags, std::optional<rawrbox::Vector2f> outerSize, std::optional<float> innerWidth);
		static void endTable();
		static void tableSetupColumn(const std::string& label, std::optional<int> flags, std::optional<float> width, lua_State* L);
		static void tableSetupScrollFreeze(int columns, int rows);
		static void tableHeadersRow();
		static void tableNextRow(std::optional<int> flags, std::optional<float> minHeight);
		static bool tableNextColumn();
		static bool tableSetColumnIndex(int column);
		[[nodiscard]] static int tableGetColumnIndex();
		[[nodiscard]] static int tableGetRowIndex();
		// ---------

		// POPUPS ----
		static void openPopup(const std::string& id, std::optional<int> flags);
		static bool beginPopup(const std::string& id, std::optional<int> flags);
		static std::tuple<bool, std::optional<bool>> beginPopupModal(const std::string& name, std::optional<bool> open, std::optional<int> flags, lua_State* L);
		static bool beginPopupContextItem(std::optional<std::string> id, std::optional<int> flags);
		static void endPopup();
		static void closeCurrentPopup();
		[[nodiscard]] static bool isPopupOpen(const std::string& id, std::optional<int> flags);
		// ---------

		// TOOLTIPS ----
		static bool beginTooltip();
		static bool beginItemTooltip();
		static void endTooltip();
		static void setTooltip(const std::string& text, lua_State* L);
		static void setItemTooltip(const std::string& text, lua_State* L);
		// ---------

		// ITEMS ----
		[[nodiscard]] static bool isItemHovered(std::optional<int> flags);
		[[nodiscard]] static bool isItemActive();
		[[nodiscard]] static bool isItemFocused();
		[[nodiscard]] static bool isItemClicked(std::optional<int> button);
		[[nodiscard]] static bool isItemVisible();
		[[nodiscard]] static bool isItemEdited();
		[[nodiscard]] static bool isItemActivated();
		[[nodiscard]] static bool isItemDeactivated();
		[[nodiscard]] static bool isItemDeactivatedAfterEdit();
		[[nodiscard]] static bool isAnyItemHovered();
		[[nodiscard]] static bool isAnyItemActive();
		[[nodiscard]] static rawrbox::Vector2f getItemRectMin();
		[[nodiscard]] static rawrbox::Vector2f getItemRectMax();
		[[nodiscard]] static rawrbox::Vector2f getItemRectSize();
		static void setItemDefaultFocus();
		// ---------

		// DISABLED ----
		static void beginDisabled(std::optional<bool> disabled);
		static void endDisabled();
		// ---------

		// MOUSE ----
		[[nodiscard]] static bool isMouseDown(int button);
		[[nodiscard]] static bool isMouseClicked(int button, std::optional<bool> repeat);
		[[nodiscard]] static bool isMouseReleased(int button);
		[[nodiscard]] static bool isMouseDoubleClicked(int button);
		[[nodiscard]] static bool isMouseDragging(int button, std::optional<float> threshold);
		[[nodiscard]] static rawrbox::Vector2f getMouseDragDelta(std::optional<int> button, std::optional<float> threshold);
		[[nodiscard]] static rawrbox::Vector2f getMousePos();
		[[nodiscard]] static bool isMouseHoveringRect(const rawrbox::Vector2f& min, const rawrbox::Vector2f& max, std::optional<bool> clip);
		// ---------

		// DRAG DROP ----
		static bool beginDragDropSource(std::optional<int> flags);
		static bool setDragDropPayload(const std::string& type, const std::string& data, std::optional<int> cond);
		static void endDragDropSource();
		static bool beginDragDropTarget();
		static std::optional<std::string> acceptDragDropPayload(const std::string& type, std::optional<int> flags);
		static void endDragDropTarget();
		// ---------

		// DRAW LISTS ----
		[[nodiscard]] static ImDrawList* getWindowDrawList();
		[[nodiscard]] static ImDrawList* getForegroundDrawList();
		[[nodiscard]] static ImDrawList* getBackgroundDrawList();
		// ---------

		// UTILS ----
		[[nodiscard]] static luabridge::LuaRef getIO(lua_State* L);
		[[nodiscard]] static double getTime();
		[[nodiscard]] static int getFrameCount();
		// ---------

		static void registerLua(lua_State* L);
	};
} // namespace rawrbox