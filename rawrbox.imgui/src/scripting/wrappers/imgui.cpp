#include <rawrbox/imgui/scripting/wrappers/imgui.hpp>
#include <rawrbox/scripting/wrappers/i18n.hpp>

#include <LuaBridge/Vector.h>

#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

namespace rawrbox {
	// PROTECTED ----
	int IMGUIWrapper::resizeText(ImGuiInputTextCallbackData* data) {
		if (data->EventFlag != ImGuiInputTextFlags_CallbackResize) return 0;

		std::string* text = static_cast<std::string*>(data->UserData);
		text->resize(static_cast<size_t>(data->BufTextLen));
		data->Buf = text->data();
		return 0;
	}
	// ---------

	// I18N ----
	std::string IMGUIWrapper::resolve(const std::string& label, lua_State* L) {
		if (!label.starts_with('#') || label.starts_with("##")) return label;

		const size_t id = label.find("##");
		if (id == std::string::npos) return rawrbox::I18NWrapper::resolve(label, L);

		return rawrbox::I18NWrapper::resolve(label.substr(0, id), L) + label.substr(id);
	}
	// ---------

	// WINDOWS ----
	std::tuple<bool, std::optional<bool>> IMGUIWrapper::beginWindow(const std::string& name, std::optional<bool> open, std::optional<int> flags, lua_State* L) {
		bool shown = open.value_or(true);
		const bool visible = ImGui::Begin(IMGUIWrapper::resolve(name, L).c_str(), open.has_value() ? &shown : nullptr, flags.value_or(ImGuiWindowFlags_None));
		return {visible, open.has_value() ? std::optional<bool>(shown) : std::nullopt};
	}

	void IMGUIWrapper::endWindow() { ImGui::End(); }

	bool IMGUIWrapper::beginChild(const std::string& id, std::optional<rawrbox::Vector2f> size, std::optional<int> childFlags, std::optional<int> windowFlags) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::BeginChild(id.c_str(), {extent.x, extent.y}, childFlags.value_or(ImGuiChildFlags_None), windowFlags.value_or(ImGuiWindowFlags_None));
	}

	void IMGUIWrapper::endChild() { ImGui::EndChild(); }

	bool IMGUIWrapper::isWindowAppearing() { return ImGui::IsWindowAppearing(); }
	bool IMGUIWrapper::isWindowHovered(std::optional<int> flags) { return ImGui::IsWindowHovered(flags.value_or(ImGuiHoveredFlags_None)); }
	bool IMGUIWrapper::isWindowFocused(std::optional<int> flags) { return ImGui::IsWindowFocused(flags.value_or(ImGuiFocusedFlags_None)); }

	rawrbox::Vector2f IMGUIWrapper::getWindowPos() {
		const ImVec2 pos = ImGui::GetWindowPos();
		return {pos.x, pos.y};
	}

	rawrbox::Vector2f IMGUIWrapper::getWindowSize() {
		const ImVec2 size = ImGui::GetWindowSize();
		return {size.x, size.y};
	}

	rawrbox::Vector2f IMGUIWrapper::getContentRegionAvail() {
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		return {avail.x, avail.y};
	}

	luabridge::LuaRef IMGUIWrapper::getMainViewport(lua_State* L) {
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		luabridge::LuaRef table = luabridge::newTable(L);
		table["pos"] = rawrbox::Vector2f{viewport->Pos.x, viewport->Pos.y};
		table["size"] = rawrbox::Vector2f{viewport->Size.x, viewport->Size.y};
		table["workPos"] = rawrbox::Vector2f{viewport->WorkPos.x, viewport->WorkPos.y};
		table["workSize"] = rawrbox::Vector2f{viewport->WorkSize.x, viewport->WorkSize.y};
		return table;
	}

	void IMGUIWrapper::setNextWindowPos(const rawrbox::Vector2f& pos, std::optional<int> cond, std::optional<rawrbox::Vector2f> pivot) {
		const rawrbox::Vector2f anchor = pivot.value_or(rawrbox::Vector2f{0.F, 0.F});
		ImGui::SetNextWindowPos({pos.x, pos.y}, cond.value_or(ImGuiCond_None), {anchor.x, anchor.y});
	}

	void IMGUIWrapper::setNextWindowSize(const rawrbox::Vector2f& size, std::optional<int> cond) {
		ImGui::SetNextWindowSize({size.x, size.y}, cond.value_or(ImGuiCond_None));
	}

	void IMGUIWrapper::setNextWindowSizeConstraints(const rawrbox::Vector2f& min, const rawrbox::Vector2f& max) {
		ImGui::SetNextWindowSizeConstraints({min.x, min.y}, {max.x, max.y});
	}

	void IMGUIWrapper::setNextWindowBgAlpha(float alpha) { ImGui::SetNextWindowBgAlpha(alpha); }
	void IMGUIWrapper::setNextWindowFocus() { ImGui::SetNextWindowFocus(); }
	void IMGUIWrapper::setWindowPos(const rawrbox::Vector2f& pos, std::optional<int> cond) { ImGui::SetWindowPos({pos.x, pos.y}, cond.value_or(ImGuiCond_None)); }
	void IMGUIWrapper::setWindowSize(const rawrbox::Vector2f& size, std::optional<int> cond) { ImGui::SetWindowSize({size.x, size.y}, cond.value_or(ImGuiCond_None)); }

	float IMGUIWrapper::getScrollY() { return ImGui::GetScrollY(); }
	float IMGUIWrapper::getScrollMaxY() { return ImGui::GetScrollMaxY(); }

	void IMGUIWrapper::setScrollY(float scroll) { ImGui::SetScrollY(scroll); }
	void IMGUIWrapper::setScrollHereY(std::optional<float> ratio) { ImGui::SetScrollHereY(ratio.value_or(0.5F)); }
	// ---------

	// STYLE ----
	void IMGUIWrapper::pushStyleColor(int idx, const rawrbox::Colorf& color) { ImGui::PushStyleColor(idx, ImVec4{color.r, color.g, color.b, color.a}); }
	void IMGUIWrapper::popStyleColor(std::optional<int> count) { ImGui::PopStyleColor(count.value_or(1)); }

	void IMGUIWrapper::pushStyleVar(int idx, const luabridge::LuaRef& value) {
		if (value.isNumber()) {
			ImGui::PushStyleVar(idx, value.unsafe_cast<float>());
			return;
		}

		const luabridge::TypeResult<rawrbox::Vector2f> vector = value.cast<rawrbox::Vector2f>();
		if (!vector) throw std::runtime_error("pushStyleVar expects a number or a Vector2");

		ImGui::PushStyleVar(idx, ImVec2{vector->x, vector->y});
	}

	void IMGUIWrapper::popStyleVar(std::optional<int> count) { ImGui::PopStyleVar(count.value_or(1)); }

	rawrbox::Colorf IMGUIWrapper::getStyleColorVec4(int idx) {
		const ImVec4& color = ImGui::GetStyleColorVec4(idx);
		return {color.x, color.y, color.z, color.w};
	}

	void IMGUIWrapper::pushItemWidth(float width) { ImGui::PushItemWidth(width); }
	void IMGUIWrapper::popItemWidth() { ImGui::PopItemWidth(); }

	void IMGUIWrapper::setNextItemWidth(float width) { ImGui::SetNextItemWidth(width); }
	float IMGUIWrapper::calcItemWidth() { return ImGui::CalcItemWidth(); }

	void IMGUIWrapper::pushTextWrapPos(std::optional<float> pos) { ImGui::PushTextWrapPos(pos.value_or(0.F)); }
	void IMGUIWrapper::popTextWrapPos() { ImGui::PopTextWrapPos(); }
	// ---------

	// IDS ----
	void IMGUIWrapper::pushID(const luabridge::LuaRef& id) {
		if (id.isString()) {
			ImGui::PushID(id.unsafe_cast<std::string>().c_str());
			return;
		}

		const luabridge::TypeResult<int> number = id.cast<int>();
		if (!number) throw std::runtime_error("pushID expects a string or an integer");

		ImGui::PushID(number.value());
	}

	void IMGUIWrapper::popID() { ImGui::PopID(); }
	ImGuiID IMGUIWrapper::getID(const std::string& id) { return ImGui::GetID(id.c_str()); }
	// ---------

	// LAYOUT ----
	void IMGUIWrapper::separator() { ImGui::Separator(); }
	void IMGUIWrapper::sameLine(std::optional<float> offset, std::optional<float> spacing) { ImGui::SameLine(offset.value_or(0.F), spacing.value_or(-1.F)); }
	void IMGUIWrapper::newLine() { ImGui::NewLine(); }
	void IMGUIWrapper::spacing() { ImGui::Spacing(); }
	void IMGUIWrapper::dummy(const rawrbox::Vector2f& size) { ImGui::Dummy({size.x, size.y}); }
	void IMGUIWrapper::indent(std::optional<float> width) { ImGui::Indent(width.value_or(0.F)); }
	void IMGUIWrapper::unindent(std::optional<float> width) { ImGui::Unindent(width.value_or(0.F)); }
	void IMGUIWrapper::beginGroup() { ImGui::BeginGroup(); }
	void IMGUIWrapper::endGroup() { ImGui::EndGroup(); }
	void IMGUIWrapper::alignTextToFramePadding() { ImGui::AlignTextToFramePadding(); }

	rawrbox::Vector2f IMGUIWrapper::getCursorPos() {
		const ImVec2 pos = ImGui::GetCursorPos();
		return {pos.x, pos.y};
	}

	void IMGUIWrapper::setCursorPos(const rawrbox::Vector2f& pos) { ImGui::SetCursorPos({pos.x, pos.y}); }

	rawrbox::Vector2f IMGUIWrapper::getCursorScreenPos() {
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		return {pos.x, pos.y};
	}

	void IMGUIWrapper::setCursorScreenPos(const rawrbox::Vector2f& pos) { ImGui::SetCursorScreenPos({pos.x, pos.y}); }

	float IMGUIWrapper::getTextLineHeight() { return ImGui::GetTextLineHeight(); }
	float IMGUIWrapper::getTextLineHeightWithSpacing() { return ImGui::GetTextLineHeightWithSpacing(); }
	float IMGUIWrapper::getFrameHeight() { return ImGui::GetFrameHeight(); }
	float IMGUIWrapper::getFrameHeightWithSpacing() { return ImGui::GetFrameHeightWithSpacing(); }
	float IMGUIWrapper::getFontSize() { return ImGui::GetFontSize(); }

	rawrbox::Vector2f IMGUIWrapper::calcTextSize(const std::string& text, std::optional<bool> hideAfterDoubleHash, std::optional<float> wrapWidth, lua_State* L) {
		const ImVec2 size = ImGui::CalcTextSize(IMGUIWrapper::resolve(text, L).c_str(), nullptr, hideAfterDoubleHash.value_or(false), wrapWidth.value_or(-1.F));
		return {size.x, size.y};
	}
	// ---------

	// TEXT ----
	void IMGUIWrapper::text(const std::string& text, lua_State* L) { ImGui::TextUnformatted(IMGUIWrapper::resolve(text, L).c_str()); }
	void IMGUIWrapper::textColored(const rawrbox::Colorf& color, const std::string& text, lua_State* L) { ImGui::TextColored({color.r, color.g, color.b, color.a}, "%s", IMGUIWrapper::resolve(text, L).c_str()); }
	void IMGUIWrapper::textDisabled(const std::string& text, lua_State* L) { ImGui::TextDisabled("%s", IMGUIWrapper::resolve(text, L).c_str()); }
	void IMGUIWrapper::textWrapped(const std::string& text, lua_State* L) { ImGui::TextWrapped("%s", IMGUIWrapper::resolve(text, L).c_str()); }
	void IMGUIWrapper::labelText(const std::string& label, const std::string& text, lua_State* L) { ImGui::LabelText(IMGUIWrapper::resolve(label, L).c_str(), "%s", IMGUIWrapper::resolve(text, L).c_str()); }
	void IMGUIWrapper::bulletText(const std::string& text, lua_State* L) { ImGui::BulletText("%s", IMGUIWrapper::resolve(text, L).c_str()); }
	void IMGUIWrapper::separatorText(const std::string& label, lua_State* L) { ImGui::SeparatorText(IMGUIWrapper::resolve(label, L).c_str()); }
	// ---------

	// WIDGETS ----
	bool IMGUIWrapper::button(const std::string& label, std::optional<rawrbox::Vector2f> size, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::Button(IMGUIWrapper::resolve(label, L).c_str(), {extent.x, extent.y});
	}

	bool IMGUIWrapper::smallButton(const std::string& label, lua_State* L) { return ImGui::SmallButton(IMGUIWrapper::resolve(label, L).c_str()); }
	bool IMGUIWrapper::invisibleButton(const std::string& id, const rawrbox::Vector2f& size, std::optional<int> flags) { return ImGui::InvisibleButton(id.c_str(), {size.x, size.y}, flags.value_or(ImGuiButtonFlags_None)); }

	bool IMGUIWrapper::imageButton(const std::string& id, rawrbox::TextureBase* texture, const rawrbox::Vector2f& size, std::optional<rawrbox::Vector2f> uv0, std::optional<rawrbox::Vector2f> uv1, std::optional<rawrbox::Colorf> background, std::optional<rawrbox::Colorf> tint) {
		const rawrbox::Vector2f min = uv0.value_or(rawrbox::Vector2f{0.F, 0.F});
		const rawrbox::Vector2f max = uv1.value_or(rawrbox::Vector2f{1.F, 1.F});
		const rawrbox::Colorf back = background.value_or(rawrbox::Colors::Transparent());
		const rawrbox::Colorf front = tint.value_or(rawrbox::Colors::White());
		return ImGui::ImageButton(id.c_str(), texture, {size.x, size.y}, {min.x, min.y}, {max.x, max.y}, {back.r, back.g, back.b, back.a}, {front.r, front.g, front.b, front.a});
	}

	void IMGUIWrapper::image(rawrbox::TextureBase* texture, const rawrbox::Vector2f& size, std::optional<rawrbox::Vector2f> uv0, std::optional<rawrbox::Vector2f> uv1) {
		const rawrbox::Vector2f min = uv0.value_or(rawrbox::Vector2f{0.F, 0.F});
		const rawrbox::Vector2f max = uv1.value_or(rawrbox::Vector2f{1.F, 1.F});
		ImGui::Image(texture, {size.x, size.y}, {min.x, min.y}, {max.x, max.y});
	}

	std::tuple<bool, bool> IMGUIWrapper::checkbox(const std::string& label, bool value, lua_State* L) {
		bool checked = value;
		const bool changed = ImGui::Checkbox(IMGUIWrapper::resolve(label, L).c_str(), &checked);
		return {changed, checked};
	}

	bool IMGUIWrapper::radioButton(const std::string& label, bool active, lua_State* L) { return ImGui::RadioButton(IMGUIWrapper::resolve(label, L).c_str(), active); }

	void IMGUIWrapper::progressBar(float fraction, std::optional<rawrbox::Vector2f> size, std::optional<std::string> overlay, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{-std::numeric_limits<float>::min(), 0.F});
		const std::optional<std::string> shown = overlay.transform([L](const std::string& text) { return IMGUIWrapper::resolve(text, L); });
		ImGui::ProgressBar(fraction, {extent.x, extent.y}, shown.has_value() ? shown->c_str() : nullptr);
	}

	void IMGUIWrapper::bullet() { ImGui::Bullet(); }

	bool IMGUIWrapper::selectable(const std::string& label, std::optional<bool> selected, std::optional<int> flags, std::optional<rawrbox::Vector2f> size, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::Selectable(IMGUIWrapper::resolve(label, L).c_str(), selected.value_or(false), flags.value_or(ImGuiSelectableFlags_None), {extent.x, extent.y});
	}

	bool IMGUIWrapper::colorButton(const std::string& id, const rawrbox::Colorf& color, std::optional<int> flags, std::optional<rawrbox::Vector2f> size) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::ColorButton(id.c_str(), {color.r, color.g, color.b, color.a}, flags.value_or(ImGuiColorEditFlags_None), {extent.x, extent.y});
	}

	bool IMGUIWrapper::beginCombo(const std::string& label, const std::string& preview, std::optional<int> flags, lua_State* L) { return ImGui::BeginCombo(IMGUIWrapper::resolve(label, L).c_str(), IMGUIWrapper::resolve(preview, L).c_str(), flags.value_or(ImGuiComboFlags_None)); }
	void IMGUIWrapper::endCombo() { ImGui::EndCombo(); }
	// ---------

	// INPUTS ----
	std::tuple<bool, std::string> IMGUIWrapper::inputText(const std::string& label, const std::string& text, std::optional<int> flags, lua_State* L) {
		std::string edited = text;
		const bool changed = ImGui::InputText(IMGUIWrapper::resolve(label, L).c_str(), edited.data(), edited.capacity() + 1, flags.value_or(ImGuiInputTextFlags_None) | ImGuiInputTextFlags_CallbackResize, &IMGUIWrapper::resizeText, &edited);
		return {changed, edited};
	}

	std::tuple<bool, std::string> IMGUIWrapper::inputTextWithHint(const std::string& label, const std::string& hint, const std::string& text, std::optional<int> flags, lua_State* L) {
		std::string edited = text;
		const bool changed = ImGui::InputTextWithHint(IMGUIWrapper::resolve(label, L).c_str(), IMGUIWrapper::resolve(hint, L).c_str(), edited.data(), edited.capacity() + 1, flags.value_or(ImGuiInputTextFlags_None) | ImGuiInputTextFlags_CallbackResize, &IMGUIWrapper::resizeText, &edited);
		return {changed, edited};
	}

	std::tuple<bool, std::string> IMGUIWrapper::inputTextMultiline(const std::string& label, const std::string& text, std::optional<rawrbox::Vector2f> size, std::optional<int> flags, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		std::string edited = text;
		const bool changed = ImGui::InputTextMultiline(IMGUIWrapper::resolve(label, L).c_str(), edited.data(), edited.capacity() + 1, {extent.x, extent.y}, flags.value_or(ImGuiInputTextFlags_None) | ImGuiInputTextFlags_CallbackResize, &IMGUIWrapper::resizeText, &edited);
		return {changed, edited};
	}

	std::tuple<bool, int> IMGUIWrapper::inputInt(const std::string& label, int value, std::optional<int> step, std::optional<int> stepFast, std::optional<int> flags, lua_State* L) {
		int current = value;
		const bool changed = ImGui::InputInt(IMGUIWrapper::resolve(label, L).c_str(), &current, step.value_or(1), stepFast.value_or(100), flags.value_or(ImGuiInputTextFlags_None));
		return {changed, current};
	}

	std::tuple<bool, float> IMGUIWrapper::inputFloat(const std::string& label, float value, std::optional<float> step, std::optional<float> stepFast, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		float current = value;
		const bool changed = ImGui::InputFloat(IMGUIWrapper::resolve(label, L).c_str(), &current, step.value_or(0.F), stepFast.value_or(0.F), format.value_or("%.3f").c_str(), flags.value_or(ImGuiInputTextFlags_None));
		return {changed, current};
	}

	std::tuple<bool, int> IMGUIWrapper::sliderInt(const std::string& label, int value, int min, int max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		int current = value;
		const bool changed = ImGui::SliderInt(IMGUIWrapper::resolve(label, L).c_str(), &current, min, max, format.value_or("%d").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, float> IMGUIWrapper::sliderFloat(const std::string& label, float value, float min, float max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		float current = value;
		const bool changed = ImGui::SliderFloat(IMGUIWrapper::resolve(label, L).c_str(), &current, min, max, format.value_or("%.3f").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, int> IMGUIWrapper::dragInt(const std::string& label, int value, std::optional<float> speed, std::optional<int> min, std::optional<int> max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		int current = value;
		const bool changed = ImGui::DragInt(IMGUIWrapper::resolve(label, L).c_str(), &current, speed.value_or(1.F), min.value_or(0), max.value_or(0), format.value_or("%d").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, float> IMGUIWrapper::dragFloat(const std::string& label, float value, std::optional<float> speed, std::optional<float> min, std::optional<float> max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		float current = value;
		const bool changed = ImGui::DragFloat(IMGUIWrapper::resolve(label, L).c_str(), &current, speed.value_or(1.F), min.value_or(0.F), max.value_or(0.F), format.value_or("%.3f").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, rawrbox::Colorf> IMGUIWrapper::colorEdit4(const std::string& label, const rawrbox::Colorf& color, std::optional<int> flags, lua_State* L) {
		std::array<float, 4> channels = {color.r, color.g, color.b, color.a};
		const bool changed = ImGui::ColorEdit4(IMGUIWrapper::resolve(label, L).c_str(), channels.data(), flags.value_or(ImGuiColorEditFlags_None));
		return {changed, rawrbox::Colorf{channels[0], channels[1], channels[2], channels[3]}};
	}
	// ---------

	// TREES ----
	bool IMGUIWrapper::treeNode(const std::string& label, std::optional<int> flags, lua_State* L) { return ImGui::TreeNodeEx(IMGUIWrapper::resolve(label, L).c_str(), flags.value_or(ImGuiTreeNodeFlags_None)); }
	void IMGUIWrapper::treePop() { ImGui::TreePop(); }
	bool IMGUIWrapper::collapsingHeader(const std::string& label, std::optional<int> flags, lua_State* L) { return ImGui::CollapsingHeader(IMGUIWrapper::resolve(label, L).c_str(), flags.value_or(ImGuiTreeNodeFlags_None)); }
	void IMGUIWrapper::setNextItemOpen(bool open, std::optional<int> cond) { ImGui::SetNextItemOpen(open, cond.value_or(ImGuiCond_None)); }
	// ---------

	// TABLES ----
	bool IMGUIWrapper::beginTable(const std::string& id, int columns, std::optional<int> flags, std::optional<rawrbox::Vector2f> outerSize, std::optional<float> innerWidth) {
		const rawrbox::Vector2f outer = outerSize.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::BeginTable(id.c_str(), columns, flags.value_or(ImGuiTableFlags_None), {outer.x, outer.y}, innerWidth.value_or(0.F));
	}

	void IMGUIWrapper::endTable() { ImGui::EndTable(); }
	void IMGUIWrapper::tableSetupColumn(const std::string& label, std::optional<int> flags, std::optional<float> width, lua_State* L) { ImGui::TableSetupColumn(IMGUIWrapper::resolve(label, L).c_str(), flags.value_or(ImGuiTableColumnFlags_None), width.value_or(0.F)); }
	void IMGUIWrapper::tableSetupScrollFreeze(int columns, int rows) { ImGui::TableSetupScrollFreeze(columns, rows); }
	void IMGUIWrapper::tableHeadersRow() { ImGui::TableHeadersRow(); }
	void IMGUIWrapper::tableNextRow(std::optional<int> flags, std::optional<float> minHeight) { ImGui::TableNextRow(flags.value_or(ImGuiTableRowFlags_None), minHeight.value_or(0.F)); }
	bool IMGUIWrapper::tableNextColumn() { return ImGui::TableNextColumn(); }
	bool IMGUIWrapper::tableSetColumnIndex(int column) { return ImGui::TableSetColumnIndex(column); }
	int IMGUIWrapper::tableGetColumnIndex() { return ImGui::TableGetColumnIndex(); }
	int IMGUIWrapper::tableGetRowIndex() { return ImGui::TableGetRowIndex(); }
	// ---------

	// POPUPS ----
	void IMGUIWrapper::openPopup(const std::string& id, std::optional<int> flags) { ImGui::OpenPopup(id.c_str(), flags.value_or(ImGuiPopupFlags_None)); }
	bool IMGUIWrapper::beginPopup(const std::string& id, std::optional<int> flags) { return ImGui::BeginPopup(id.c_str(), flags.value_or(ImGuiWindowFlags_None)); }

	std::tuple<bool, std::optional<bool>> IMGUIWrapper::beginPopupModal(const std::string& name, std::optional<bool> open, std::optional<int> flags, lua_State* L) {
		bool shown = open.value_or(true);
		const bool visible = ImGui::BeginPopupModal(IMGUIWrapper::resolve(name, L).c_str(), open.has_value() ? &shown : nullptr, flags.value_or(ImGuiWindowFlags_None));
		return {visible, open.has_value() ? std::optional<bool>(shown) : std::nullopt};
	}

	bool IMGUIWrapper::beginPopupContextItem(std::optional<std::string> id, std::optional<int> flags) { return ImGui::BeginPopupContextItem(id.has_value() ? id->c_str() : nullptr, flags.value_or(ImGuiPopupFlags_None)); }
	void IMGUIWrapper::endPopup() { ImGui::EndPopup(); }
	void IMGUIWrapper::closeCurrentPopup() { ImGui::CloseCurrentPopup(); }
	bool IMGUIWrapper::isPopupOpen(const std::string& id, std::optional<int> flags) { return ImGui::IsPopupOpen(id.c_str(), flags.value_or(ImGuiPopupFlags_None)); }
	// ---------

	// TOOLTIPS ----
	bool IMGUIWrapper::beginTooltip() { return ImGui::BeginTooltip(); }
	bool IMGUIWrapper::beginItemTooltip() { return ImGui::BeginItemTooltip(); }
	void IMGUIWrapper::endTooltip() { ImGui::EndTooltip(); }
	void IMGUIWrapper::setTooltip(const std::string& text, lua_State* L) { ImGui::SetTooltip("%s", IMGUIWrapper::resolve(text, L).c_str()); }
	void IMGUIWrapper::setItemTooltip(const std::string& text, lua_State* L) { ImGui::SetItemTooltip("%s", IMGUIWrapper::resolve(text, L).c_str()); }
	// ---------

	// ITEMS ----
	bool IMGUIWrapper::isItemHovered(std::optional<int> flags) { return ImGui::IsItemHovered(flags.value_or(ImGuiHoveredFlags_None)); }
	bool IMGUIWrapper::isItemActive() { return ImGui::IsItemActive(); }
	bool IMGUIWrapper::isItemFocused() { return ImGui::IsItemFocused(); }
	bool IMGUIWrapper::isItemClicked(std::optional<int> button) { return ImGui::IsItemClicked(button.value_or(ImGuiMouseButton_Left)); }
	bool IMGUIWrapper::isItemVisible() { return ImGui::IsItemVisible(); }
	bool IMGUIWrapper::isItemEdited() { return ImGui::IsItemEdited(); }
	bool IMGUIWrapper::isItemActivated() { return ImGui::IsItemActivated(); }
	bool IMGUIWrapper::isItemDeactivated() { return ImGui::IsItemDeactivated(); }
	bool IMGUIWrapper::isItemDeactivatedAfterEdit() { return ImGui::IsItemDeactivatedAfterEdit(); }
	bool IMGUIWrapper::isAnyItemHovered() { return ImGui::IsAnyItemHovered(); }
	bool IMGUIWrapper::isAnyItemActive() { return ImGui::IsAnyItemActive(); }

	rawrbox::Vector2f IMGUIWrapper::getItemRectMin() {
		const ImVec2 min = ImGui::GetItemRectMin();
		return {min.x, min.y};
	}

	rawrbox::Vector2f IMGUIWrapper::getItemRectMax() {
		const ImVec2 max = ImGui::GetItemRectMax();
		return {max.x, max.y};
	}

	rawrbox::Vector2f IMGUIWrapper::getItemRectSize() {
		const ImVec2 size = ImGui::GetItemRectSize();
		return {size.x, size.y};
	}

	void IMGUIWrapper::setItemDefaultFocus() { ImGui::SetItemDefaultFocus(); }
	// ---------

	// DISABLED ----
	void IMGUIWrapper::beginDisabled(std::optional<bool> disabled) { ImGui::BeginDisabled(disabled.value_or(true)); }
	void IMGUIWrapper::endDisabled() { ImGui::EndDisabled(); }
	// ---------

	// MOUSE ----
	bool IMGUIWrapper::isMouseDown(int button) { return ImGui::IsMouseDown(button); }
	bool IMGUIWrapper::isMouseClicked(int button, std::optional<bool> repeat) { return ImGui::IsMouseClicked(button, repeat.value_or(false)); }
	bool IMGUIWrapper::isMouseReleased(int button) { return ImGui::IsMouseReleased(button); }
	bool IMGUIWrapper::isMouseDoubleClicked(int button) { return ImGui::IsMouseDoubleClicked(button); }
	bool IMGUIWrapper::isMouseDragging(int button, std::optional<float> threshold) { return ImGui::IsMouseDragging(button, threshold.value_or(-1.F)); }

	rawrbox::Vector2f IMGUIWrapper::getMouseDragDelta(std::optional<int> button, std::optional<float> threshold) {
		const ImVec2 delta = ImGui::GetMouseDragDelta(button.value_or(ImGuiMouseButton_Left), threshold.value_or(-1.F));
		return {delta.x, delta.y};
	}

	rawrbox::Vector2f IMGUIWrapper::getMousePos() {
		const ImVec2 pos = ImGui::GetMousePos();
		return {pos.x, pos.y};
	}

	bool IMGUIWrapper::isMouseHoveringRect(const rawrbox::Vector2f& min, const rawrbox::Vector2f& max, std::optional<bool> clip) { return ImGui::IsMouseHoveringRect({min.x, min.y}, {max.x, max.y}, clip.value_or(true)); }
	// ---------

	// DRAG DROP ----
	bool IMGUIWrapper::beginDragDropSource(std::optional<int> flags) { return ImGui::BeginDragDropSource(flags.value_or(ImGuiDragDropFlags_None)); }
	bool IMGUIWrapper::setDragDropPayload(const std::string& type, const std::string& data, std::optional<int> cond) { return ImGui::SetDragDropPayload(type.c_str(), data.empty() ? nullptr : data.data(), data.size(), cond.value_or(ImGuiCond_None)); }
	void IMGUIWrapper::endDragDropSource() { ImGui::EndDragDropSource(); }
	bool IMGUIWrapper::beginDragDropTarget() { return ImGui::BeginDragDropTarget(); }

	std::optional<std::string> IMGUIWrapper::acceptDragDropPayload(const std::string& type, std::optional<int> flags) {
		const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(type.c_str(), flags.value_or(ImGuiDragDropFlags_None));
		if (payload == nullptr) return std::nullopt;

		return std::string(static_cast<const char*>(payload->Data), static_cast<size_t>(payload->DataSize));
	}

	void IMGUIWrapper::endDragDropTarget() { ImGui::EndDragDropTarget(); }
	// ---------

	// DRAW LISTS ----
	ImDrawList* IMGUIWrapper::getWindowDrawList() { return ImGui::GetWindowDrawList(); }
	ImDrawList* IMGUIWrapper::getForegroundDrawList() { return ImGui::GetForegroundDrawList(); }
	ImDrawList* IMGUIWrapper::getBackgroundDrawList() { return ImGui::GetBackgroundDrawList(); }
	// ---------

	// UTILS ----
	luabridge::LuaRef IMGUIWrapper::getIO(lua_State* L) {
		const ImGuiIO& io = ImGui::GetIO();
		luabridge::LuaRef table = luabridge::newTable(L);
		table["deltaTime"] = io.DeltaTime;
		table["framerate"] = io.Framerate;
		table["displaySize"] = rawrbox::Vector2f{io.DisplaySize.x, io.DisplaySize.y};
		table["mousePos"] = rawrbox::Vector2f{io.MousePos.x, io.MousePos.y};
		table["mouseDelta"] = rawrbox::Vector2f{io.MouseDelta.x, io.MouseDelta.y};
		table["mouseWheel"] = io.MouseWheel;
		table["mouseWheelH"] = io.MouseWheelH;
		table["keyCtrl"] = io.KeyCtrl;
		table["keyShift"] = io.KeyShift;
		table["keyAlt"] = io.KeyAlt;
		table["keySuper"] = io.KeySuper;
		table["wantCaptureMouse"] = io.WantCaptureMouse;
		table["wantCaptureKeyboard"] = io.WantCaptureKeyboard;
		table["wantTextInput"] = io.WantTextInput;
		return table;
	}

	double IMGUIWrapper::getTime() { return ImGui::GetTime(); }
	int IMGUIWrapper::getFrameCount() { return ImGui::GetFrameCount(); }
	// ---------

	void IMGUIWrapper::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginClass<ImDrawList>("ImDrawList")

		    // UTILS ----
		    .addProperty("flags", &ImDrawList::Flags, &ImDrawList::Flags)
		    // ---------

		    // SHAPES ----
		    .addFunction("addLine", +[](ImDrawList* list, const rawrbox::Vector2f& from, const rawrbox::Vector2f& to, const rawrbox::Colorf& color, std::optional<float> thickness) { list->AddLine({from.x, from.y}, {to.x, to.y}, color.pack(), thickness.value_or(1.F)); })
		    .addFunction("addRect", +[](ImDrawList* list, const rawrbox::Vector2f& min, const rawrbox::Vector2f& max, const rawrbox::Colorf& color, std::optional<float> rounding, std::optional<int> flags, std::optional<float> thickness) { list->AddRect({min.x, min.y}, {max.x, max.y}, color.pack(), rounding.value_or(0.F), flags.value_or(ImDrawFlags_None), thickness.value_or(1.F)); })
		    .addFunction("addRectFilled", +[](ImDrawList* list, const rawrbox::Vector2f& min, const rawrbox::Vector2f& max, const rawrbox::Colorf& color, std::optional<float> rounding, std::optional<int> flags) { list->AddRectFilled({min.x, min.y}, {max.x, max.y}, color.pack(), rounding.value_or(0.F), flags.value_or(ImDrawFlags_None)); })
		    .addFunction("addTriangle", +[](ImDrawList* list, const rawrbox::Vector2f& a, const rawrbox::Vector2f& b, const rawrbox::Vector2f& c, const rawrbox::Colorf& color, std::optional<float> thickness) { list->AddTriangle({a.x, a.y}, {b.x, b.y}, {c.x, c.y}, color.pack(), thickness.value_or(1.F)); })
		    .addFunction("addTriangleFilled", +[](ImDrawList* list, const rawrbox::Vector2f& a, const rawrbox::Vector2f& b, const rawrbox::Vector2f& c, const rawrbox::Colorf& color) { list->AddTriangleFilled({a.x, a.y}, {b.x, b.y}, {c.x, c.y}, color.pack()); })
		    .addFunction("addCircle", +[](ImDrawList* list, const rawrbox::Vector2f& center, float radius, const rawrbox::Colorf& color, std::optional<int> segments, std::optional<float> thickness) { list->AddCircle({center.x, center.y}, radius, color.pack(), segments.value_or(0), thickness.value_or(1.F)); })
		    .addFunction("addCircleFilled", +[](ImDrawList* list, const rawrbox::Vector2f& center, float radius, const rawrbox::Colorf& color, std::optional<int> segments) { list->AddCircleFilled({center.x, center.y}, radius, color.pack(), segments.value_or(0)); })
		    .addFunction("addPolyline", +[](ImDrawList* list, const std::vector<rawrbox::Vector2f>& points, const rawrbox::Colorf& color, std::optional<int> flags, std::optional<float> thickness) {
			    std::vector<ImVec2> path = {};
			    path.reserve(points.size());
			    for (const rawrbox::Vector2f& point : points) {
				    path.emplace_back(point.x, point.y);
			    }

			    list->AddPolyline(path.data(), static_cast<int>(path.size()), color.pack(), flags.value_or(ImDrawFlags_None), thickness.value_or(1.F)); })
		    .addFunction("addConvexPolyFilled", +[](ImDrawList* list, const std::vector<rawrbox::Vector2f>& points, const rawrbox::Colorf& color) {
			    std::vector<ImVec2> path = {};
			    path.reserve(points.size());
			    for (const rawrbox::Vector2f& point : points) {
				    path.emplace_back(point.x, point.y);
			    }

			    list->AddConvexPolyFilled(path.data(), static_cast<int>(path.size()), color.pack()); })
		    .addFunction("addText", +[](ImDrawList* list, const rawrbox::Vector2f& pos, const rawrbox::Colorf& color, const std::string& text, lua_State* L) { list->AddText({pos.x, pos.y}, color.pack(), IMGUIWrapper::resolve(text, L).c_str()); })
		    .addFunction("addImage", +[](ImDrawList* list, rawrbox::TextureBase* texture, const rawrbox::Vector2f& min, const rawrbox::Vector2f& max, std::optional<rawrbox::Vector2f> uvMin, std::optional<rawrbox::Vector2f> uvMax, std::optional<rawrbox::Colorf> color) {
			    const rawrbox::Vector2f uv0 = uvMin.value_or(rawrbox::Vector2f{0.F, 0.F});
			    const rawrbox::Vector2f uv1 = uvMax.value_or(rawrbox::Vector2f{1.F, 1.F});
			    list->AddImage(texture, {min.x, min.y}, {max.x, max.y}, {uv0.x, uv0.y}, {uv1.x, uv1.y}, color.value_or(rawrbox::Colors::White()).pack()); })
		    // ---------

		    // PATHS ----
		    .addFunction("pathClear", &ImDrawList::PathClear)
		    .addFunction("pathLineTo", +[](ImDrawList* list, const rawrbox::Vector2f& pos) { list->PathLineTo({pos.x, pos.y}); })
		    .addFunction("pathArcTo", +[](ImDrawList* list, const rawrbox::Vector2f& center, float radius, float min, float max, std::optional<int> segments) { list->PathArcTo({center.x, center.y}, radius, min, max, segments.value_or(0)); })
		    .addFunction("pathFillConvex", +[](ImDrawList* list, const rawrbox::Colorf& color) { list->PathFillConvex(color.pack()); })
		    .addFunction("pathFillConcave", +[](ImDrawList* list, const rawrbox::Colorf& color) { list->PathFillConcave(color.pack()); })
		    .addFunction("pathStroke", +[](ImDrawList* list, const rawrbox::Colorf& color, std::optional<int> flags, std::optional<float> thickness) { list->PathStroke(color.pack(), flags.value_or(ImDrawFlags_None), thickness.value_or(1.F)); })
		    // ---------

		    .endClass()

		    .beginClass<ImGuiListClipper>("ImGuiListClipper")
		    .addConstructor<void (*)()>()

		    // UTILS ----
		    .addFunction("begin", +[](ImGuiListClipper* clipper, int count, std::optional<float> itemHeight) { clipper->Begin(count, itemHeight.value_or(-1.F)); })
		    .addFunction("step", &ImGuiListClipper::Step)
		    .addFunction("includeItemByIndex", &ImGuiListClipper::IncludeItemByIndex)
		    .addFunction("includeItemsByIndex", &ImGuiListClipper::IncludeItemsByIndex)

		    .addProperty("displayStart", &ImGuiListClipper::DisplayStart)
		    .addProperty("displayEnd", &ImGuiListClipper::DisplayEnd)
		    .addProperty("itemsCount", &ImGuiListClipper::ItemsCount)
		    // ---------

		    .endClass()

		    .beginNamespace("imgui", {})

		    // WINDOWS ----
		    .addFunction("beginWindow", &IMGUIWrapper::beginWindow)
		    .addFunction("endWindow", &IMGUIWrapper::endWindow)
		    .addFunction("beginChild", &IMGUIWrapper::beginChild)
		    .addFunction("endChild", &IMGUIWrapper::endChild)
		    .addFunction("isWindowAppearing", &IMGUIWrapper::isWindowAppearing)
		    .addFunction("isWindowHovered", &IMGUIWrapper::isWindowHovered)
		    .addFunction("isWindowFocused", &IMGUIWrapper::isWindowFocused)
		    .addFunction("getWindowPos", &IMGUIWrapper::getWindowPos)
		    .addFunction("getWindowSize", &IMGUIWrapper::getWindowSize)
		    .addFunction("getContentRegionAvail", &IMGUIWrapper::getContentRegionAvail)
		    .addFunction("getMainViewport", &IMGUIWrapper::getMainViewport)
		    .addFunction("setNextWindowPos", &IMGUIWrapper::setNextWindowPos)
		    .addFunction("setNextWindowSize", &IMGUIWrapper::setNextWindowSize)
		    .addFunction("setNextWindowSizeConstraints", &IMGUIWrapper::setNextWindowSizeConstraints)
		    .addFunction("setNextWindowBgAlpha", &IMGUIWrapper::setNextWindowBgAlpha)
		    .addFunction("setNextWindowFocus", &IMGUIWrapper::setNextWindowFocus)
		    .addFunction("setWindowPos", &IMGUIWrapper::setWindowPos)
		    .addFunction("setWindowSize", &IMGUIWrapper::setWindowSize)
		    .addFunction("getScrollY", &IMGUIWrapper::getScrollY)
		    .addFunction("getScrollMaxY", &IMGUIWrapper::getScrollMaxY)
		    .addFunction("setScrollY", &IMGUIWrapper::setScrollY)
		    .addFunction("setScrollHereY", &IMGUIWrapper::setScrollHereY)
		    // ---------

		    // STYLE ----
		    .addFunction("pushStyleColor", &IMGUIWrapper::pushStyleColor)
		    .addFunction("popStyleColor", &IMGUIWrapper::popStyleColor)
		    .addFunction("pushStyleVar", &IMGUIWrapper::pushStyleVar)
		    .addFunction("popStyleVar", &IMGUIWrapper::popStyleVar)
		    .addFunction("getStyleColorVec4", &IMGUIWrapper::getStyleColorVec4)
		    .addFunction("pushItemWidth", &IMGUIWrapper::pushItemWidth)
		    .addFunction("popItemWidth", &IMGUIWrapper::popItemWidth)
		    .addFunction("setNextItemWidth", &IMGUIWrapper::setNextItemWidth)
		    .addFunction("calcItemWidth", &IMGUIWrapper::calcItemWidth)
		    .addFunction("pushTextWrapPos", &IMGUIWrapper::pushTextWrapPos)
		    .addFunction("popTextWrapPos", &IMGUIWrapper::popTextWrapPos)
		    // ---------

		    // IDS ----
		    .addFunction("pushID", &IMGUIWrapper::pushID)
		    .addFunction("popID", &IMGUIWrapper::popID)
		    .addFunction("getID", &IMGUIWrapper::getID)
		    // ---------

		    // LAYOUT ----
		    .addFunction("separator", &IMGUIWrapper::separator)
		    .addFunction("sameLine", &IMGUIWrapper::sameLine)
		    .addFunction("newLine", &IMGUIWrapper::newLine)
		    .addFunction("spacing", &IMGUIWrapper::spacing)
		    .addFunction("dummy", &IMGUIWrapper::dummy)
		    .addFunction("indent", &IMGUIWrapper::indent)
		    .addFunction("unindent", &IMGUIWrapper::unindent)
		    .addFunction("beginGroup", &IMGUIWrapper::beginGroup)
		    .addFunction("endGroup", &IMGUIWrapper::endGroup)
		    .addFunction("alignTextToFramePadding", &IMGUIWrapper::alignTextToFramePadding)
		    .addFunction("getCursorPos", &IMGUIWrapper::getCursorPos)
		    .addFunction("setCursorPos", &IMGUIWrapper::setCursorPos)
		    .addFunction("getCursorScreenPos", &IMGUIWrapper::getCursorScreenPos)
		    .addFunction("setCursorScreenPos", &IMGUIWrapper::setCursorScreenPos)
		    .addFunction("getTextLineHeight", &IMGUIWrapper::getTextLineHeight)
		    .addFunction("getTextLineHeightWithSpacing", &IMGUIWrapper::getTextLineHeightWithSpacing)
		    .addFunction("getFrameHeight", &IMGUIWrapper::getFrameHeight)
		    .addFunction("getFrameHeightWithSpacing", &IMGUIWrapper::getFrameHeightWithSpacing)
		    .addFunction("getFontSize", &IMGUIWrapper::getFontSize)
		    .addFunction("calcTextSize", &IMGUIWrapper::calcTextSize)
		    // ---------

		    // TEXT ----
		    .addFunction("text", &IMGUIWrapper::text)
		    .addFunction("textColored", &IMGUIWrapper::textColored)
		    .addFunction("textDisabled", &IMGUIWrapper::textDisabled)
		    .addFunction("textWrapped", &IMGUIWrapper::textWrapped)
		    .addFunction("labelText", &IMGUIWrapper::labelText)
		    .addFunction("bulletText", &IMGUIWrapper::bulletText)
		    .addFunction("separatorText", &IMGUIWrapper::separatorText)
		    // ---------

		    // WIDGETS ----
		    .addFunction("button", &IMGUIWrapper::button)
		    .addFunction("smallButton", &IMGUIWrapper::smallButton)
		    .addFunction("invisibleButton", &IMGUIWrapper::invisibleButton)
		    .addFunction("imageButton", &IMGUIWrapper::imageButton)
		    .addFunction("image", &IMGUIWrapper::image)
		    .addFunction("checkbox", &IMGUIWrapper::checkbox)
		    .addFunction("radioButton", &IMGUIWrapper::radioButton)
		    .addFunction("progressBar", &IMGUIWrapper::progressBar)
		    .addFunction("bullet", &IMGUIWrapper::bullet)
		    .addFunction("selectable", &IMGUIWrapper::selectable)
		    .addFunction("colorButton", &IMGUIWrapper::colorButton)
		    .addFunction("beginCombo", &IMGUIWrapper::beginCombo)
		    .addFunction("endCombo", &IMGUIWrapper::endCombo)
		    // ---------

		    // INPUTS ----
		    .addFunction("inputText", &IMGUIWrapper::inputText)
		    .addFunction("inputTextWithHint", &IMGUIWrapper::inputTextWithHint)
		    .addFunction("inputTextMultiline", &IMGUIWrapper::inputTextMultiline)
		    .addFunction("inputInt", &IMGUIWrapper::inputInt)
		    .addFunction("inputFloat", &IMGUIWrapper::inputFloat)
		    .addFunction("sliderInt", &IMGUIWrapper::sliderInt)
		    .addFunction("sliderFloat", &IMGUIWrapper::sliderFloat)
		    .addFunction("dragInt", &IMGUIWrapper::dragInt)
		    .addFunction("dragFloat", &IMGUIWrapper::dragFloat)
		    .addFunction("colorEdit4", &IMGUIWrapper::colorEdit4)
		    // ---------

		    // TREES ----
		    .addFunction("treeNode", &IMGUIWrapper::treeNode)
		    .addFunction("treePop", &IMGUIWrapper::treePop)
		    .addFunction("collapsingHeader", &IMGUIWrapper::collapsingHeader)
		    .addFunction("setNextItemOpen", &IMGUIWrapper::setNextItemOpen)
		    // ---------

		    // TABLES ----
		    .addFunction("beginTable", &IMGUIWrapper::beginTable)
		    .addFunction("endTable", &IMGUIWrapper::endTable)
		    .addFunction("tableSetupColumn", &IMGUIWrapper::tableSetupColumn)
		    .addFunction("tableSetupScrollFreeze", &IMGUIWrapper::tableSetupScrollFreeze)
		    .addFunction("tableHeadersRow", &IMGUIWrapper::tableHeadersRow)
		    .addFunction("tableNextRow", &IMGUIWrapper::tableNextRow)
		    .addFunction("tableNextColumn", &IMGUIWrapper::tableNextColumn)
		    .addFunction("tableSetColumnIndex", &IMGUIWrapper::tableSetColumnIndex)
		    .addFunction("tableGetColumnIndex", &IMGUIWrapper::tableGetColumnIndex)
		    .addFunction("tableGetRowIndex", &IMGUIWrapper::tableGetRowIndex)
		    // ---------

		    // POPUPS ----
		    .addFunction("openPopup", &IMGUIWrapper::openPopup)
		    .addFunction("beginPopup", &IMGUIWrapper::beginPopup)
		    .addFunction("beginPopupModal", &IMGUIWrapper::beginPopupModal)
		    .addFunction("beginPopupContextItem", &IMGUIWrapper::beginPopupContextItem)
		    .addFunction("endPopup", &IMGUIWrapper::endPopup)
		    .addFunction("closeCurrentPopup", &IMGUIWrapper::closeCurrentPopup)
		    .addFunction("isPopupOpen", &IMGUIWrapper::isPopupOpen)
		    // ---------

		    // TOOLTIPS ----
		    .addFunction("beginTooltip", &IMGUIWrapper::beginTooltip)
		    .addFunction("beginItemTooltip", &IMGUIWrapper::beginItemTooltip)
		    .addFunction("endTooltip", &IMGUIWrapper::endTooltip)
		    .addFunction("setTooltip", &IMGUIWrapper::setTooltip)
		    .addFunction("setItemTooltip", &IMGUIWrapper::setItemTooltip)
		    // ---------

		    // ITEMS ----
		    .addFunction("isItemHovered", &IMGUIWrapper::isItemHovered)
		    .addFunction("isItemActive", &IMGUIWrapper::isItemActive)
		    .addFunction("isItemFocused", &IMGUIWrapper::isItemFocused)
		    .addFunction("isItemClicked", &IMGUIWrapper::isItemClicked)
		    .addFunction("isItemVisible", &IMGUIWrapper::isItemVisible)
		    .addFunction("isItemEdited", &IMGUIWrapper::isItemEdited)
		    .addFunction("isItemActivated", &IMGUIWrapper::isItemActivated)
		    .addFunction("isItemDeactivated", &IMGUIWrapper::isItemDeactivated)
		    .addFunction("isItemDeactivatedAfterEdit", &IMGUIWrapper::isItemDeactivatedAfterEdit)
		    .addFunction("isAnyItemHovered", &IMGUIWrapper::isAnyItemHovered)
		    .addFunction("isAnyItemActive", &IMGUIWrapper::isAnyItemActive)
		    .addFunction("getItemRectMin", &IMGUIWrapper::getItemRectMin)
		    .addFunction("getItemRectMax", &IMGUIWrapper::getItemRectMax)
		    .addFunction("getItemRectSize", &IMGUIWrapper::getItemRectSize)
		    .addFunction("setItemDefaultFocus", &IMGUIWrapper::setItemDefaultFocus)
		    // ---------

		    // DISABLED ----
		    .addFunction("beginDisabled", &IMGUIWrapper::beginDisabled)
		    .addFunction("endDisabled", &IMGUIWrapper::endDisabled)
		    // ---------

		    // MOUSE ----
		    .addFunction("isMouseDown", &IMGUIWrapper::isMouseDown)
		    .addFunction("isMouseClicked", &IMGUIWrapper::isMouseClicked)
		    .addFunction("isMouseReleased", &IMGUIWrapper::isMouseReleased)
		    .addFunction("isMouseDoubleClicked", &IMGUIWrapper::isMouseDoubleClicked)
		    .addFunction("isMouseDragging", &IMGUIWrapper::isMouseDragging)
		    .addFunction("getMouseDragDelta", &IMGUIWrapper::getMouseDragDelta)
		    .addFunction("getMousePos", &IMGUIWrapper::getMousePos)
		    .addFunction("isMouseHoveringRect", &IMGUIWrapper::isMouseHoveringRect)
		    // ---------

		    // DRAG DROP ----
		    .addFunction("beginDragDropSource", &IMGUIWrapper::beginDragDropSource)
		    .addFunction("setDragDropPayload", &IMGUIWrapper::setDragDropPayload)
		    .addFunction("endDragDropSource", &IMGUIWrapper::endDragDropSource)
		    .addFunction("beginDragDropTarget", &IMGUIWrapper::beginDragDropTarget)
		    .addFunction("acceptDragDropPayload", &IMGUIWrapper::acceptDragDropPayload)
		    .addFunction("endDragDropTarget", &IMGUIWrapper::endDragDropTarget)
		    // ---------

		    // DRAW LISTS ----
		    .addFunction("getWindowDrawList", &IMGUIWrapper::getWindowDrawList)
		    .addFunction("getForegroundDrawList", &IMGUIWrapper::getForegroundDrawList)
		    .addFunction("getBackgroundDrawList", &IMGUIWrapper::getBackgroundDrawList)
		    // ---------

		    // UTILS ----
		    .addFunction("getIO", &IMGUIWrapper::getIO)
		    .addFunction("getTime", &IMGUIWrapper::getTime)
		    .addFunction("getFrameCount", &IMGUIWrapper::getFrameCount)
		    // ---------

		    .endNamespace();
	}
} // namespace rawrbox