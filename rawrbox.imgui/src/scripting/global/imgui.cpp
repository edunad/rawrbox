#include <rawrbox/imgui/scripting/global/imgui.hpp>
#include <rawrbox/scripting/wrappers/i18n.hpp>

#include <LuaBridge/Vector.h>

#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

namespace rawrbox {
	// PROTECTED ----
	int IMGUIGlobal::resizeText(ImGuiInputTextCallbackData* data) {
		if (data->EventFlag != ImGuiInputTextFlags_CallbackResize) return 0;

		auto* text = static_cast<std::string*>(data->UserData);
		text->resize(static_cast<size_t>(data->BufTextLen));
		data->Buf = text->data();
		return 0;
	}
	// ---------

	// I18N ----
	std::string IMGUIGlobal::resolve(const std::string& label, lua_State* L) {
		if (!label.starts_with('#') || label.starts_with("##")) return label;

		const size_t id = label.find("##");
		if (id == std::string::npos) return rawrbox::I18NWrapper::resolve(label, L);

		return rawrbox::I18NWrapper::resolve(label.substr(0, id), L) + label.substr(id);
	}
	// ---------

	// WINDOWS ----
	std::tuple<bool, std::optional<bool>> IMGUIGlobal::beginWindow(const std::string& name, std::optional<bool> open, std::optional<int> flags, lua_State* L) {
		bool shown = open.value_or(true);
		const bool visible = ImGui::Begin(IMGUIGlobal::resolve(name, L).c_str(), open.has_value() ? &shown : nullptr, flags.value_or(ImGuiWindowFlags_None));
		return {visible, open.has_value() ? std::optional<bool>(shown) : std::nullopt};
	}

	void IMGUIGlobal::endWindow() { ImGui::End(); }

	bool IMGUIGlobal::beginChild(const std::string& id, std::optional<rawrbox::Vector2f> size, std::optional<int> childFlags, std::optional<int> windowFlags) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::BeginChild(id.c_str(), {extent.x, extent.y}, childFlags.value_or(ImGuiChildFlags_None), windowFlags.value_or(ImGuiWindowFlags_None));
	}

	void IMGUIGlobal::endChild() { ImGui::EndChild(); }

	bool IMGUIGlobal::isWindowAppearing() { return ImGui::IsWindowAppearing(); }
	bool IMGUIGlobal::isWindowHovered(std::optional<int> flags) { return ImGui::IsWindowHovered(flags.value_or(ImGuiHoveredFlags_None)); }
	bool IMGUIGlobal::isWindowFocused(std::optional<int> flags) { return ImGui::IsWindowFocused(flags.value_or(ImGuiFocusedFlags_None)); }

	rawrbox::Vector2f IMGUIGlobal::getWindowPos() {
		const ImVec2 pos = ImGui::GetWindowPos();
		return {pos.x, pos.y};
	}

	rawrbox::Vector2f IMGUIGlobal::getWindowSize() {
		const ImVec2 size = ImGui::GetWindowSize();
		return {size.x, size.y};
	}

	rawrbox::Vector2f IMGUIGlobal::getContentRegionAvail() {
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		return {avail.x, avail.y};
	}

	luabridge::LuaRef IMGUIGlobal::getMainViewport(lua_State* L) {
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		luabridge::LuaRef table = luabridge::newTable(L);
		table["pos"] = rawrbox::Vector2f{viewport->Pos.x, viewport->Pos.y};
		table["size"] = rawrbox::Vector2f{viewport->Size.x, viewport->Size.y};
		table["workPos"] = rawrbox::Vector2f{viewport->WorkPos.x, viewport->WorkPos.y};
		table["workSize"] = rawrbox::Vector2f{viewport->WorkSize.x, viewport->WorkSize.y};
		return table;
	}

	void IMGUIGlobal::setNextWindowPos(const rawrbox::Vector2f& pos, std::optional<int> cond, std::optional<rawrbox::Vector2f> pivot) {
		const rawrbox::Vector2f anchor = pivot.value_or(rawrbox::Vector2f{0.F, 0.F});
		ImGui::SetNextWindowPos({pos.x, pos.y}, cond.value_or(ImGuiCond_None), {anchor.x, anchor.y});
	}

	void IMGUIGlobal::setNextWindowSize(const rawrbox::Vector2f& size, std::optional<int> cond) {
		ImGui::SetNextWindowSize({size.x, size.y}, cond.value_or(ImGuiCond_None));
	}

	void IMGUIGlobal::setNextWindowSizeConstraints(const rawrbox::Vector2f& min, const rawrbox::Vector2f& max) {
		ImGui::SetNextWindowSizeConstraints({min.x, min.y}, {max.x, max.y});
	}

	void IMGUIGlobal::setNextWindowBgAlpha(float alpha) { ImGui::SetNextWindowBgAlpha(alpha); }
	void IMGUIGlobal::setNextWindowFocus() { ImGui::SetNextWindowFocus(); }
	void IMGUIGlobal::setWindowPos(const rawrbox::Vector2f& pos, std::optional<int> cond) { ImGui::SetWindowPos({pos.x, pos.y}, cond.value_or(ImGuiCond_None)); }
	void IMGUIGlobal::setWindowSize(const rawrbox::Vector2f& size, std::optional<int> cond) { ImGui::SetWindowSize({size.x, size.y}, cond.value_or(ImGuiCond_None)); }

	float IMGUIGlobal::getScrollY() { return ImGui::GetScrollY(); }
	float IMGUIGlobal::getScrollMaxY() { return ImGui::GetScrollMaxY(); }

	void IMGUIGlobal::setScrollY(float scroll) { ImGui::SetScrollY(scroll); }
	void IMGUIGlobal::setScrollHereY(std::optional<float> ratio) { ImGui::SetScrollHereY(ratio.value_or(0.5F)); }
	// ---------

	// STYLE ----
	void IMGUIGlobal::pushStyleColor(int idx, const rawrbox::Colorf& color) { ImGui::PushStyleColor(idx, ImVec4{color.r, color.g, color.b, color.a}); }
	void IMGUIGlobal::popStyleColor(std::optional<int> count) { ImGui::PopStyleColor(count.value_or(1)); }

	void IMGUIGlobal::pushStyleVar(int idx, const luabridge::LuaRef& value) {
		if (value.isNumber()) {
			ImGui::PushStyleVar(idx, value.unsafe_cast<float>());
			return;
		}

		const luabridge::TypeResult<rawrbox::Vector2f> vector = value.cast<rawrbox::Vector2f>();
		if (!vector) throw std::runtime_error("pushStyleVar expects a number or a Vector2");

		ImGui::PushStyleVar(idx, ImVec2{vector->x, vector->y});
	}

	void IMGUIGlobal::popStyleVar(std::optional<int> count) { ImGui::PopStyleVar(count.value_or(1)); }

	rawrbox::Colorf IMGUIGlobal::getStyleColorVec4(int idx) {
		const ImVec4& color = ImGui::GetStyleColorVec4(idx);
		return {color.x, color.y, color.z, color.w};
	}

	void IMGUIGlobal::pushItemWidth(float width) { ImGui::PushItemWidth(width); }
	void IMGUIGlobal::popItemWidth() { ImGui::PopItemWidth(); }

	void IMGUIGlobal::setNextItemWidth(float width) { ImGui::SetNextItemWidth(width); }
	float IMGUIGlobal::calcItemWidth() { return ImGui::CalcItemWidth(); }

	void IMGUIGlobal::pushTextWrapPos(std::optional<float> pos) { ImGui::PushTextWrapPos(pos.value_or(0.F)); }
	void IMGUIGlobal::popTextWrapPos() { ImGui::PopTextWrapPos(); }
	// ---------

	// IDS ----
	void IMGUIGlobal::pushID(const luabridge::LuaRef& id) {
		if (id.isString()) {
			ImGui::PushID(id.unsafe_cast<std::string>().c_str());
			return;
		}

		const luabridge::TypeResult<int> number = id.cast<int>();
		if (!number) throw std::runtime_error("pushID expects a string or an integer");

		ImGui::PushID(number.value());
	}

	void IMGUIGlobal::popID() { ImGui::PopID(); }
	ImGuiID IMGUIGlobal::getID(const std::string& id) { return ImGui::GetID(id.c_str()); }
	// ---------

	// LAYOUT ----
	void IMGUIGlobal::separator() { ImGui::Separator(); }
	void IMGUIGlobal::sameLine(std::optional<float> offset, std::optional<float> spacing) { ImGui::SameLine(offset.value_or(0.F), spacing.value_or(-1.F)); }
	void IMGUIGlobal::newLine() { ImGui::NewLine(); }
	void IMGUIGlobal::spacing() { ImGui::Spacing(); }
	void IMGUIGlobal::dummy(const rawrbox::Vector2f& size) { ImGui::Dummy({size.x, size.y}); }
	void IMGUIGlobal::indent(std::optional<float> width) { ImGui::Indent(width.value_or(0.F)); }
	void IMGUIGlobal::unindent(std::optional<float> width) { ImGui::Unindent(width.value_or(0.F)); }
	void IMGUIGlobal::beginGroup() { ImGui::BeginGroup(); }
	void IMGUIGlobal::endGroup() { ImGui::EndGroup(); }
	void IMGUIGlobal::alignTextToFramePadding() { ImGui::AlignTextToFramePadding(); }

	rawrbox::Vector2f IMGUIGlobal::getCursorPos() {
		const ImVec2 pos = ImGui::GetCursorPos();
		return {pos.x, pos.y};
	}

	void IMGUIGlobal::setCursorPos(const rawrbox::Vector2f& pos) { ImGui::SetCursorPos({pos.x, pos.y}); }

	rawrbox::Vector2f IMGUIGlobal::getCursorScreenPos() {
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		return {pos.x, pos.y};
	}

	void IMGUIGlobal::setCursorScreenPos(const rawrbox::Vector2f& pos) { ImGui::SetCursorScreenPos({pos.x, pos.y}); }

	float IMGUIGlobal::getTextLineHeight() { return ImGui::GetTextLineHeight(); }
	float IMGUIGlobal::getTextLineHeightWithSpacing() { return ImGui::GetTextLineHeightWithSpacing(); }
	float IMGUIGlobal::getFrameHeight() { return ImGui::GetFrameHeight(); }
	float IMGUIGlobal::getFrameHeightWithSpacing() { return ImGui::GetFrameHeightWithSpacing(); }
	float IMGUIGlobal::getFontSize() { return ImGui::GetFontSize(); }

	rawrbox::Vector2f IMGUIGlobal::calcTextSize(const std::string& text, std::optional<bool> hideAfterDoubleHash, std::optional<float> wrapWidth, lua_State* L) {
		const ImVec2 size = ImGui::CalcTextSize(IMGUIGlobal::resolve(text, L).c_str(), nullptr, hideAfterDoubleHash.value_or(false), wrapWidth.value_or(-1.F));
		return {size.x, size.y};
	}
	// ---------

	// TEXT ----
	void IMGUIGlobal::text(const std::string& text, lua_State* L) { ImGui::TextUnformatted(IMGUIGlobal::resolve(text, L).c_str()); }
	void IMGUIGlobal::textColored(const rawrbox::Colorf& color, const std::string& text, lua_State* L) { ImGui::TextColored({color.r, color.g, color.b, color.a}, "%s", IMGUIGlobal::resolve(text, L).c_str()); }
	void IMGUIGlobal::textDisabled(const std::string& text, lua_State* L) { ImGui::TextDisabled("%s", IMGUIGlobal::resolve(text, L).c_str()); }
	void IMGUIGlobal::textWrapped(const std::string& text, lua_State* L) { ImGui::TextWrapped("%s", IMGUIGlobal::resolve(text, L).c_str()); }
	void IMGUIGlobal::labelText(const std::string& label, const std::string& text, lua_State* L) { ImGui::LabelText(IMGUIGlobal::resolve(label, L).c_str(), "%s", IMGUIGlobal::resolve(text, L).c_str()); }
	void IMGUIGlobal::bulletText(const std::string& text, lua_State* L) { ImGui::BulletText("%s", IMGUIGlobal::resolve(text, L).c_str()); }
	void IMGUIGlobal::separatorText(const std::string& label, lua_State* L) { ImGui::SeparatorText(IMGUIGlobal::resolve(label, L).c_str()); }
	// ---------

	// WIDGETS ----
	bool IMGUIGlobal::button(const std::string& label, std::optional<rawrbox::Vector2f> size, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::Button(IMGUIGlobal::resolve(label, L).c_str(), {extent.x, extent.y});
	}

	bool IMGUIGlobal::smallButton(const std::string& label, lua_State* L) { return ImGui::SmallButton(IMGUIGlobal::resolve(label, L).c_str()); }
	bool IMGUIGlobal::invisibleButton(const std::string& id, const rawrbox::Vector2f& size, std::optional<int> flags) { return ImGui::InvisibleButton(id.c_str(), {size.x, size.y}, flags.value_or(ImGuiButtonFlags_None)); }

	bool IMGUIGlobal::imageButton(const std::string& id, rawrbox::TextureBase* texture, const rawrbox::Vector2f& size, std::optional<rawrbox::Vector2f> uv0, std::optional<rawrbox::Vector2f> uv1, std::optional<rawrbox::Colorf> background, std::optional<rawrbox::Colorf> tint) {
		const rawrbox::Vector2f min = uv0.value_or(rawrbox::Vector2f{0.F, 0.F});
		const rawrbox::Vector2f max = uv1.value_or(rawrbox::Vector2f{1.F, 1.F});
		const rawrbox::Colorf back = background.value_or(rawrbox::Colors::Transparent());
		const rawrbox::Colorf front = tint.value_or(rawrbox::Colors::White());
		return ImGui::ImageButton(id.c_str(), texture, {size.x, size.y}, {min.x, min.y}, {max.x, max.y}, {back.r, back.g, back.b, back.a}, {front.r, front.g, front.b, front.a});
	}

	void IMGUIGlobal::image(rawrbox::TextureBase* texture, const rawrbox::Vector2f& size, std::optional<rawrbox::Vector2f> uv0, std::optional<rawrbox::Vector2f> uv1) {
		const rawrbox::Vector2f min = uv0.value_or(rawrbox::Vector2f{0.F, 0.F});
		const rawrbox::Vector2f max = uv1.value_or(rawrbox::Vector2f{1.F, 1.F});
		ImGui::Image(texture, {size.x, size.y}, {min.x, min.y}, {max.x, max.y});
	}

	std::tuple<bool, bool> IMGUIGlobal::checkbox(const std::string& label, bool value, lua_State* L) {
		bool checked = value;
		const bool changed = ImGui::Checkbox(IMGUIGlobal::resolve(label, L).c_str(), &checked);
		return {changed, checked};
	}

	bool IMGUIGlobal::radioButton(const std::string& label, bool active, lua_State* L) { return ImGui::RadioButton(IMGUIGlobal::resolve(label, L).c_str(), active); }

	void IMGUIGlobal::progressBar(float fraction, std::optional<rawrbox::Vector2f> size, std::optional<std::string> overlay, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{-std::numeric_limits<float>::min(), 0.F});
		const std::optional<std::string> shown = overlay.transform([L](const std::string& text) { return IMGUIGlobal::resolve(text, L); });
		ImGui::ProgressBar(fraction, {extent.x, extent.y}, shown.has_value() ? shown->c_str() : nullptr);
	}

	void IMGUIGlobal::bullet() { ImGui::Bullet(); }

	bool IMGUIGlobal::selectable(const std::string& label, std::optional<bool> selected, std::optional<int> flags, std::optional<rawrbox::Vector2f> size, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::Selectable(IMGUIGlobal::resolve(label, L).c_str(), selected.value_or(false), flags.value_or(ImGuiSelectableFlags_None), {extent.x, extent.y});
	}

	bool IMGUIGlobal::colorButton(const std::string& id, const rawrbox::Colorf& color, std::optional<int> flags, std::optional<rawrbox::Vector2f> size) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::ColorButton(id.c_str(), {color.r, color.g, color.b, color.a}, flags.value_or(ImGuiColorEditFlags_None), {extent.x, extent.y});
	}

	bool IMGUIGlobal::beginCombo(const std::string& label, const std::string& preview, std::optional<int> flags, lua_State* L) { return ImGui::BeginCombo(IMGUIGlobal::resolve(label, L).c_str(), IMGUIGlobal::resolve(preview, L).c_str(), flags.value_or(ImGuiComboFlags_None)); }
	void IMGUIGlobal::endCombo() { ImGui::EndCombo(); }
	// ---------

	// INPUTS ----
	std::tuple<bool, std::string> IMGUIGlobal::inputText(const std::string& label, const std::string& text, std::optional<int> flags, lua_State* L) {
		std::string edited = text;
		const bool changed = ImGui::InputText(IMGUIGlobal::resolve(label, L).c_str(), edited.data(), edited.capacity() + 1, flags.value_or(ImGuiInputTextFlags_None) | ImGuiInputTextFlags_CallbackResize, &IMGUIGlobal::resizeText, &edited);
		return {changed, edited};
	}

	std::tuple<bool, std::string> IMGUIGlobal::inputTextWithHint(const std::string& label, const std::string& hint, const std::string& text, std::optional<int> flags, lua_State* L) {
		std::string edited = text;
		const bool changed = ImGui::InputTextWithHint(IMGUIGlobal::resolve(label, L).c_str(), IMGUIGlobal::resolve(hint, L).c_str(), edited.data(), edited.capacity() + 1, flags.value_or(ImGuiInputTextFlags_None) | ImGuiInputTextFlags_CallbackResize, &IMGUIGlobal::resizeText, &edited);
		return {changed, edited};
	}

	std::tuple<bool, std::string> IMGUIGlobal::inputTextMultiline(const std::string& label, const std::string& text, std::optional<rawrbox::Vector2f> size, std::optional<int> flags, lua_State* L) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{0.F, 0.F});
		std::string edited = text;
		const bool changed = ImGui::InputTextMultiline(IMGUIGlobal::resolve(label, L).c_str(), edited.data(), edited.capacity() + 1, {extent.x, extent.y}, flags.value_or(ImGuiInputTextFlags_None) | ImGuiInputTextFlags_CallbackResize, &IMGUIGlobal::resizeText, &edited);
		return {changed, edited};
	}

	std::tuple<bool, int> IMGUIGlobal::inputInt(const std::string& label, int value, std::optional<int> step, std::optional<int> stepFast, std::optional<int> flags, lua_State* L) {
		int current = value;
		const bool changed = ImGui::InputInt(IMGUIGlobal::resolve(label, L).c_str(), &current, step.value_or(1), stepFast.value_or(100), flags.value_or(ImGuiInputTextFlags_None));
		return {changed, current};
	}

	std::tuple<bool, float> IMGUIGlobal::inputFloat(const std::string& label, float value, std::optional<float> step, std::optional<float> stepFast, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		float current = value;
		const bool changed = ImGui::InputFloat(IMGUIGlobal::resolve(label, L).c_str(), &current, step.value_or(0.F), stepFast.value_or(0.F), format.value_or("%.3f").c_str(), flags.value_or(ImGuiInputTextFlags_None));
		return {changed, current};
	}

	std::tuple<bool, int> IMGUIGlobal::sliderInt(const std::string& label, int value, int min, int max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		int current = value;
		const bool changed = ImGui::SliderInt(IMGUIGlobal::resolve(label, L).c_str(), &current, min, max, format.value_or("%d").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, float> IMGUIGlobal::sliderFloat(const std::string& label, float value, float min, float max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		float current = value;
		const bool changed = ImGui::SliderFloat(IMGUIGlobal::resolve(label, L).c_str(), &current, min, max, format.value_or("%.3f").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, int> IMGUIGlobal::dragInt(const std::string& label, int value, std::optional<float> speed, std::optional<int> min, std::optional<int> max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		int current = value;
		const bool changed = ImGui::DragInt(IMGUIGlobal::resolve(label, L).c_str(), &current, speed.value_or(1.F), min.value_or(0), max.value_or(0), format.value_or("%d").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, float> IMGUIGlobal::dragFloat(const std::string& label, float value, std::optional<float> speed, std::optional<float> min, std::optional<float> max, std::optional<std::string> format, std::optional<int> flags, lua_State* L) {
		float current = value;
		const bool changed = ImGui::DragFloat(IMGUIGlobal::resolve(label, L).c_str(), &current, speed.value_or(1.F), min.value_or(0.F), max.value_or(0.F), format.value_or("%.3f").c_str(), flags.value_or(ImGuiSliderFlags_None));
		return {changed, current};
	}

	std::tuple<bool, rawrbox::Colorf> IMGUIGlobal::colorEdit4(const std::string& label, const rawrbox::Colorf& color, std::optional<int> flags, lua_State* L) {
		std::array<float, 4> channels = {color.r, color.g, color.b, color.a};
		const bool changed = ImGui::ColorEdit4(IMGUIGlobal::resolve(label, L).c_str(), channels.data(), flags.value_or(ImGuiColorEditFlags_None));
		return {changed, rawrbox::Colorf{channels[0], channels[1], channels[2], channels[3]}};
	}
	// ---------

	// TREES ----
	bool IMGUIGlobal::treeNode(const std::string& label, std::optional<int> flags, lua_State* L) { return ImGui::TreeNodeEx(IMGUIGlobal::resolve(label, L).c_str(), flags.value_or(ImGuiTreeNodeFlags_None)); }
	void IMGUIGlobal::treePop() { ImGui::TreePop(); }
	bool IMGUIGlobal::collapsingHeader(const std::string& label, std::optional<int> flags, lua_State* L) { return ImGui::CollapsingHeader(IMGUIGlobal::resolve(label, L).c_str(), flags.value_or(ImGuiTreeNodeFlags_None)); }
	void IMGUIGlobal::setNextItemOpen(bool open, std::optional<int> cond) { ImGui::SetNextItemOpen(open, cond.value_or(ImGuiCond_None)); }
	// ---------

	// TABLES ----
	bool IMGUIGlobal::beginTable(const std::string& id, int columns, std::optional<int> flags, std::optional<rawrbox::Vector2f> outerSize, std::optional<float> innerWidth) {
		const rawrbox::Vector2f outer = outerSize.value_or(rawrbox::Vector2f{0.F, 0.F});
		return ImGui::BeginTable(id.c_str(), columns, flags.value_or(ImGuiTableFlags_None), {outer.x, outer.y}, innerWidth.value_or(0.F));
	}

	void IMGUIGlobal::endTable() { ImGui::EndTable(); }
	void IMGUIGlobal::tableSetupColumn(const std::string& label, std::optional<int> flags, std::optional<float> width, lua_State* L) { ImGui::TableSetupColumn(IMGUIGlobal::resolve(label, L).c_str(), flags.value_or(ImGuiTableColumnFlags_None), width.value_or(0.F)); }
	void IMGUIGlobal::tableSetupScrollFreeze(int columns, int rows) { ImGui::TableSetupScrollFreeze(columns, rows); }
	void IMGUIGlobal::tableHeadersRow() { ImGui::TableHeadersRow(); }
	void IMGUIGlobal::tableNextRow(std::optional<int> flags, std::optional<float> minHeight) { ImGui::TableNextRow(flags.value_or(ImGuiTableRowFlags_None), minHeight.value_or(0.F)); }
	bool IMGUIGlobal::tableNextColumn() { return ImGui::TableNextColumn(); }
	bool IMGUIGlobal::tableSetColumnIndex(int column) { return ImGui::TableSetColumnIndex(column); }
	int IMGUIGlobal::tableGetColumnIndex() { return ImGui::TableGetColumnIndex(); }
	int IMGUIGlobal::tableGetRowIndex() { return ImGui::TableGetRowIndex(); }
	// ---------

	// POPUPS ----
	void IMGUIGlobal::openPopup(const std::string& id, std::optional<int> flags) { ImGui::OpenPopup(id.c_str(), flags.value_or(ImGuiPopupFlags_None)); }
	bool IMGUIGlobal::beginPopup(const std::string& id, std::optional<int> flags) { return ImGui::BeginPopup(id.c_str(), flags.value_or(ImGuiWindowFlags_None)); }

	std::tuple<bool, std::optional<bool>> IMGUIGlobal::beginPopupModal(const std::string& name, std::optional<bool> open, std::optional<int> flags, lua_State* L) {
		bool shown = open.value_or(true);
		const bool visible = ImGui::BeginPopupModal(IMGUIGlobal::resolve(name, L).c_str(), open.has_value() ? &shown : nullptr, flags.value_or(ImGuiWindowFlags_None));
		return {visible, open.has_value() ? std::optional<bool>(shown) : std::nullopt};
	}

	bool IMGUIGlobal::beginPopupContextItem(std::optional<std::string> id, std::optional<int> flags) { return ImGui::BeginPopupContextItem(id.has_value() ? id->c_str() : nullptr, flags.value_or(ImGuiPopupFlags_None)); }
	void IMGUIGlobal::endPopup() { ImGui::EndPopup(); }
	void IMGUIGlobal::closeCurrentPopup() { ImGui::CloseCurrentPopup(); }
	bool IMGUIGlobal::isPopupOpen(const std::string& id, std::optional<int> flags) { return ImGui::IsPopupOpen(id.c_str(), flags.value_or(ImGuiPopupFlags_None)); }
	// ---------

	// TOOLTIPS ----
	bool IMGUIGlobal::beginTooltip() { return ImGui::BeginTooltip(); }
	bool IMGUIGlobal::beginItemTooltip() { return ImGui::BeginItemTooltip(); }
	void IMGUIGlobal::endTooltip() { ImGui::EndTooltip(); }
	void IMGUIGlobal::setTooltip(const std::string& text, lua_State* L) { ImGui::SetTooltip("%s", IMGUIGlobal::resolve(text, L).c_str()); }
	void IMGUIGlobal::setItemTooltip(const std::string& text, lua_State* L) { ImGui::SetItemTooltip("%s", IMGUIGlobal::resolve(text, L).c_str()); }
	// ---------

	// ITEMS ----
	bool IMGUIGlobal::isItemHovered(std::optional<int> flags) { return ImGui::IsItemHovered(flags.value_or(ImGuiHoveredFlags_None)); }
	bool IMGUIGlobal::isItemActive() { return ImGui::IsItemActive(); }
	bool IMGUIGlobal::isItemFocused() { return ImGui::IsItemFocused(); }
	bool IMGUIGlobal::isItemClicked(std::optional<int> button) { return ImGui::IsItemClicked(button.value_or(ImGuiMouseButton_Left)); }
	bool IMGUIGlobal::isItemVisible() { return ImGui::IsItemVisible(); }
	bool IMGUIGlobal::isItemEdited() { return ImGui::IsItemEdited(); }
	bool IMGUIGlobal::isItemActivated() { return ImGui::IsItemActivated(); }
	bool IMGUIGlobal::isItemDeactivated() { return ImGui::IsItemDeactivated(); }
	bool IMGUIGlobal::isItemDeactivatedAfterEdit() { return ImGui::IsItemDeactivatedAfterEdit(); }
	bool IMGUIGlobal::isAnyItemHovered() { return ImGui::IsAnyItemHovered(); }
	bool IMGUIGlobal::isAnyItemActive() { return ImGui::IsAnyItemActive(); }

	rawrbox::Vector2f IMGUIGlobal::getItemRectMin() {
		const ImVec2 min = ImGui::GetItemRectMin();
		return {min.x, min.y};
	}

	rawrbox::Vector2f IMGUIGlobal::getItemRectMax() {
		const ImVec2 max = ImGui::GetItemRectMax();
		return {max.x, max.y};
	}

	rawrbox::Vector2f IMGUIGlobal::getItemRectSize() {
		const ImVec2 size = ImGui::GetItemRectSize();
		return {size.x, size.y};
	}

	void IMGUIGlobal::setItemDefaultFocus() { ImGui::SetItemDefaultFocus(); }
	// ---------

	// DISABLED ----
	void IMGUIGlobal::beginDisabled(std::optional<bool> disabled) { ImGui::BeginDisabled(disabled.value_or(true)); }
	void IMGUIGlobal::endDisabled() { ImGui::EndDisabled(); }
	// ---------

	// MOUSE ----
	bool IMGUIGlobal::isMouseDown(int button) { return ImGui::IsMouseDown(button); }
	bool IMGUIGlobal::isMouseClicked(int button, std::optional<bool> repeat) { return ImGui::IsMouseClicked(button, repeat.value_or(false)); }
	bool IMGUIGlobal::isMouseReleased(int button) { return ImGui::IsMouseReleased(button); }
	bool IMGUIGlobal::isMouseDoubleClicked(int button) { return ImGui::IsMouseDoubleClicked(button); }
	bool IMGUIGlobal::isMouseDragging(int button, std::optional<float> threshold) { return ImGui::IsMouseDragging(button, threshold.value_or(-1.F)); }

	rawrbox::Vector2f IMGUIGlobal::getMouseDragDelta(std::optional<int> button, std::optional<float> threshold) {
		const ImVec2 delta = ImGui::GetMouseDragDelta(button.value_or(ImGuiMouseButton_Left), threshold.value_or(-1.F));
		return {delta.x, delta.y};
	}

	rawrbox::Vector2f IMGUIGlobal::getMousePos() {
		const ImVec2 pos = ImGui::GetMousePos();
		return {pos.x, pos.y};
	}

	bool IMGUIGlobal::isMouseHoveringRect(const rawrbox::Vector2f& min, const rawrbox::Vector2f& max, std::optional<bool> clip) { return ImGui::IsMouseHoveringRect({min.x, min.y}, {max.x, max.y}, clip.value_or(true)); }
	// ---------

	// DRAG DROP ----
	bool IMGUIGlobal::beginDragDropSource(std::optional<int> flags) { return ImGui::BeginDragDropSource(flags.value_or(ImGuiDragDropFlags_None)); }
	bool IMGUIGlobal::setDragDropPayload(const std::string& type, const std::string& data, std::optional<int> cond) { return ImGui::SetDragDropPayload(type.c_str(), data.empty() ? nullptr : data.data(), data.size(), cond.value_or(ImGuiCond_None)); }
	void IMGUIGlobal::endDragDropSource() { ImGui::EndDragDropSource(); }
	bool IMGUIGlobal::beginDragDropTarget() { return ImGui::BeginDragDropTarget(); }

	std::optional<std::string> IMGUIGlobal::acceptDragDropPayload(const std::string& type, std::optional<int> flags) {
		const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(type.c_str(), flags.value_or(ImGuiDragDropFlags_None));
		if (payload == nullptr) return std::nullopt;

		return std::string(static_cast<const char*>(payload->Data), static_cast<size_t>(payload->DataSize));
	}

	void IMGUIGlobal::endDragDropTarget() { ImGui::EndDragDropTarget(); }
	// ---------

	// DRAW LISTS ----
	ImDrawList* IMGUIGlobal::getWindowDrawList() { return ImGui::GetWindowDrawList(); }
	ImDrawList* IMGUIGlobal::getForegroundDrawList() { return ImGui::GetForegroundDrawList(); }
	ImDrawList* IMGUIGlobal::getBackgroundDrawList() { return ImGui::GetBackgroundDrawList(); }
	// ---------

	// UTILS ----
	luabridge::LuaRef IMGUIGlobal::getIO(lua_State* L) {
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

	double IMGUIGlobal::getTime() { return ImGui::GetTime(); }
	int IMGUIGlobal::getFrameCount() { return ImGui::GetFrameCount(); }
	// ---------

	void IMGUIGlobal::registerLua(lua_State* L) {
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
			    for (const auto& point : points) {
				    path.emplace_back(point.x, point.y);
			    }

			    list->AddPolyline(path.data(), static_cast<int>(path.size()), color.pack(), flags.value_or(ImDrawFlags_None), thickness.value_or(1.F)); })
		    .addFunction("addConvexPolyFilled", +[](ImDrawList* list, const std::vector<rawrbox::Vector2f>& points, const rawrbox::Colorf& color) {
			    std::vector<ImVec2> path = {};
			    path.reserve(points.size());
			    for (const auto& point : points) {
				    path.emplace_back(point.x, point.y);
			    }

			    list->AddConvexPolyFilled(path.data(), static_cast<int>(path.size()), color.pack()); })
		    .addFunction("addText", +[](ImDrawList* list, const rawrbox::Vector2f& pos, const rawrbox::Colorf& color, const std::string& text, lua_State* L) { list->AddText({pos.x, pos.y}, color.pack(), IMGUIGlobal::resolve(text, L).c_str()); })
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
		    .addFunction("beginWindow", &IMGUIGlobal::beginWindow)
		    .addFunction("endWindow", &IMGUIGlobal::endWindow)
		    .addFunction("beginChild", &IMGUIGlobal::beginChild)
		    .addFunction("endChild", &IMGUIGlobal::endChild)
		    .addFunction("isWindowAppearing", &IMGUIGlobal::isWindowAppearing)
		    .addFunction("isWindowHovered", &IMGUIGlobal::isWindowHovered)
		    .addFunction("isWindowFocused", &IMGUIGlobal::isWindowFocused)
		    .addFunction("getWindowPos", &IMGUIGlobal::getWindowPos)
		    .addFunction("getWindowSize", &IMGUIGlobal::getWindowSize)
		    .addFunction("getContentRegionAvail", &IMGUIGlobal::getContentRegionAvail)
		    .addFunction("getMainViewport", &IMGUIGlobal::getMainViewport)
		    .addFunction("setNextWindowPos", &IMGUIGlobal::setNextWindowPos)
		    .addFunction("setNextWindowSize", &IMGUIGlobal::setNextWindowSize)
		    .addFunction("setNextWindowSizeConstraints", &IMGUIGlobal::setNextWindowSizeConstraints)
		    .addFunction("setNextWindowBgAlpha", &IMGUIGlobal::setNextWindowBgAlpha)
		    .addFunction("setNextWindowFocus", &IMGUIGlobal::setNextWindowFocus)
		    .addFunction("setWindowPos", &IMGUIGlobal::setWindowPos)
		    .addFunction("setWindowSize", &IMGUIGlobal::setWindowSize)
		    .addFunction("getScrollY", &IMGUIGlobal::getScrollY)
		    .addFunction("getScrollMaxY", &IMGUIGlobal::getScrollMaxY)
		    .addFunction("setScrollY", &IMGUIGlobal::setScrollY)
		    .addFunction("setScrollHereY", &IMGUIGlobal::setScrollHereY)
		    // ---------

		    // STYLE ----
		    .addFunction("pushStyleColor", &IMGUIGlobal::pushStyleColor)
		    .addFunction("popStyleColor", &IMGUIGlobal::popStyleColor)
		    .addFunction("pushStyleVar", &IMGUIGlobal::pushStyleVar)
		    .addFunction("popStyleVar", &IMGUIGlobal::popStyleVar)
		    .addFunction("getStyleColorVec4", &IMGUIGlobal::getStyleColorVec4)
		    .addFunction("pushItemWidth", &IMGUIGlobal::pushItemWidth)
		    .addFunction("popItemWidth", &IMGUIGlobal::popItemWidth)
		    .addFunction("setNextItemWidth", &IMGUIGlobal::setNextItemWidth)
		    .addFunction("calcItemWidth", &IMGUIGlobal::calcItemWidth)
		    .addFunction("pushTextWrapPos", &IMGUIGlobal::pushTextWrapPos)
		    .addFunction("popTextWrapPos", &IMGUIGlobal::popTextWrapPos)
		    // ---------

		    // IDS ----
		    .addFunction("pushID", &IMGUIGlobal::pushID)
		    .addFunction("popID", &IMGUIGlobal::popID)
		    .addFunction("getID", &IMGUIGlobal::getID)
		    // ---------

		    // LAYOUT ----
		    .addFunction("separator", &IMGUIGlobal::separator)
		    .addFunction("sameLine", &IMGUIGlobal::sameLine)
		    .addFunction("newLine", &IMGUIGlobal::newLine)
		    .addFunction("spacing", &IMGUIGlobal::spacing)
		    .addFunction("dummy", &IMGUIGlobal::dummy)
		    .addFunction("indent", &IMGUIGlobal::indent)
		    .addFunction("unindent", &IMGUIGlobal::unindent)
		    .addFunction("beginGroup", &IMGUIGlobal::beginGroup)
		    .addFunction("endGroup", &IMGUIGlobal::endGroup)
		    .addFunction("alignTextToFramePadding", &IMGUIGlobal::alignTextToFramePadding)
		    .addFunction("getCursorPos", &IMGUIGlobal::getCursorPos)
		    .addFunction("setCursorPos", &IMGUIGlobal::setCursorPos)
		    .addFunction("getCursorScreenPos", &IMGUIGlobal::getCursorScreenPos)
		    .addFunction("setCursorScreenPos", &IMGUIGlobal::setCursorScreenPos)
		    .addFunction("getTextLineHeight", &IMGUIGlobal::getTextLineHeight)
		    .addFunction("getTextLineHeightWithSpacing", &IMGUIGlobal::getTextLineHeightWithSpacing)
		    .addFunction("getFrameHeight", &IMGUIGlobal::getFrameHeight)
		    .addFunction("getFrameHeightWithSpacing", &IMGUIGlobal::getFrameHeightWithSpacing)
		    .addFunction("getFontSize", &IMGUIGlobal::getFontSize)
		    .addFunction("calcTextSize", &IMGUIGlobal::calcTextSize)
		    // ---------

		    // TEXT ----
		    .addFunction("text", &IMGUIGlobal::text)
		    .addFunction("textColored", &IMGUIGlobal::textColored)
		    .addFunction("textDisabled", &IMGUIGlobal::textDisabled)
		    .addFunction("textWrapped", &IMGUIGlobal::textWrapped)
		    .addFunction("labelText", &IMGUIGlobal::labelText)
		    .addFunction("bulletText", &IMGUIGlobal::bulletText)
		    .addFunction("separatorText", &IMGUIGlobal::separatorText)
		    // ---------

		    // WIDGETS ----
		    .addFunction("button", &IMGUIGlobal::button)
		    .addFunction("smallButton", &IMGUIGlobal::smallButton)
		    .addFunction("invisibleButton", &IMGUIGlobal::invisibleButton)
		    .addFunction("imageButton", &IMGUIGlobal::imageButton)
		    .addFunction("image", &IMGUIGlobal::image)
		    .addFunction("checkbox", &IMGUIGlobal::checkbox)
		    .addFunction("radioButton", &IMGUIGlobal::radioButton)
		    .addFunction("progressBar", &IMGUIGlobal::progressBar)
		    .addFunction("bullet", &IMGUIGlobal::bullet)
		    .addFunction("selectable", &IMGUIGlobal::selectable)
		    .addFunction("colorButton", &IMGUIGlobal::colorButton)
		    .addFunction("beginCombo", &IMGUIGlobal::beginCombo)
		    .addFunction("endCombo", &IMGUIGlobal::endCombo)
		    // ---------

		    // INPUTS ----
		    .addFunction("inputText", &IMGUIGlobal::inputText)
		    .addFunction("inputTextWithHint", &IMGUIGlobal::inputTextWithHint)
		    .addFunction("inputTextMultiline", &IMGUIGlobal::inputTextMultiline)
		    .addFunction("inputInt", &IMGUIGlobal::inputInt)
		    .addFunction("inputFloat", &IMGUIGlobal::inputFloat)
		    .addFunction("sliderInt", &IMGUIGlobal::sliderInt)
		    .addFunction("sliderFloat", &IMGUIGlobal::sliderFloat)
		    .addFunction("dragInt", &IMGUIGlobal::dragInt)
		    .addFunction("dragFloat", &IMGUIGlobal::dragFloat)
		    .addFunction("colorEdit4", &IMGUIGlobal::colorEdit4)
		    // ---------

		    // TREES ----
		    .addFunction("treeNode", &IMGUIGlobal::treeNode)
		    .addFunction("treePop", &IMGUIGlobal::treePop)
		    .addFunction("collapsingHeader", &IMGUIGlobal::collapsingHeader)
		    .addFunction("setNextItemOpen", &IMGUIGlobal::setNextItemOpen)
		    // ---------

		    // TABLES ----
		    .addFunction("beginTable", &IMGUIGlobal::beginTable)
		    .addFunction("endTable", &IMGUIGlobal::endTable)
		    .addFunction("tableSetupColumn", &IMGUIGlobal::tableSetupColumn)
		    .addFunction("tableSetupScrollFreeze", &IMGUIGlobal::tableSetupScrollFreeze)
		    .addFunction("tableHeadersRow", &IMGUIGlobal::tableHeadersRow)
		    .addFunction("tableNextRow", &IMGUIGlobal::tableNextRow)
		    .addFunction("tableNextColumn", &IMGUIGlobal::tableNextColumn)
		    .addFunction("tableSetColumnIndex", &IMGUIGlobal::tableSetColumnIndex)
		    .addFunction("tableGetColumnIndex", &IMGUIGlobal::tableGetColumnIndex)
		    .addFunction("tableGetRowIndex", &IMGUIGlobal::tableGetRowIndex)
		    // ---------

		    // POPUPS ----
		    .addFunction("openPopup", &IMGUIGlobal::openPopup)
		    .addFunction("beginPopup", &IMGUIGlobal::beginPopup)
		    .addFunction("beginPopupModal", &IMGUIGlobal::beginPopupModal)
		    .addFunction("beginPopupContextItem", &IMGUIGlobal::beginPopupContextItem)
		    .addFunction("endPopup", &IMGUIGlobal::endPopup)
		    .addFunction("closeCurrentPopup", &IMGUIGlobal::closeCurrentPopup)
		    .addFunction("isPopupOpen", &IMGUIGlobal::isPopupOpen)
		    // ---------

		    // TOOLTIPS ----
		    .addFunction("beginTooltip", &IMGUIGlobal::beginTooltip)
		    .addFunction("beginItemTooltip", &IMGUIGlobal::beginItemTooltip)
		    .addFunction("endTooltip", &IMGUIGlobal::endTooltip)
		    .addFunction("setTooltip", &IMGUIGlobal::setTooltip)
		    .addFunction("setItemTooltip", &IMGUIGlobal::setItemTooltip)
		    // ---------

		    // ITEMS ----
		    .addFunction("isItemHovered", &IMGUIGlobal::isItemHovered)
		    .addFunction("isItemActive", &IMGUIGlobal::isItemActive)
		    .addFunction("isItemFocused", &IMGUIGlobal::isItemFocused)
		    .addFunction("isItemClicked", &IMGUIGlobal::isItemClicked)
		    .addFunction("isItemVisible", &IMGUIGlobal::isItemVisible)
		    .addFunction("isItemEdited", &IMGUIGlobal::isItemEdited)
		    .addFunction("isItemActivated", &IMGUIGlobal::isItemActivated)
		    .addFunction("isItemDeactivated", &IMGUIGlobal::isItemDeactivated)
		    .addFunction("isItemDeactivatedAfterEdit", &IMGUIGlobal::isItemDeactivatedAfterEdit)
		    .addFunction("isAnyItemHovered", &IMGUIGlobal::isAnyItemHovered)
		    .addFunction("isAnyItemActive", &IMGUIGlobal::isAnyItemActive)
		    .addFunction("getItemRectMin", &IMGUIGlobal::getItemRectMin)
		    .addFunction("getItemRectMax", &IMGUIGlobal::getItemRectMax)
		    .addFunction("getItemRectSize", &IMGUIGlobal::getItemRectSize)
		    .addFunction("setItemDefaultFocus", &IMGUIGlobal::setItemDefaultFocus)
		    // ---------

		    // DISABLED ----
		    .addFunction("beginDisabled", &IMGUIGlobal::beginDisabled)
		    .addFunction("endDisabled", &IMGUIGlobal::endDisabled)
		    // ---------

		    // MOUSE ----
		    .addFunction("isMouseDown", &IMGUIGlobal::isMouseDown)
		    .addFunction("isMouseClicked", &IMGUIGlobal::isMouseClicked)
		    .addFunction("isMouseReleased", &IMGUIGlobal::isMouseReleased)
		    .addFunction("isMouseDoubleClicked", &IMGUIGlobal::isMouseDoubleClicked)
		    .addFunction("isMouseDragging", &IMGUIGlobal::isMouseDragging)
		    .addFunction("getMouseDragDelta", &IMGUIGlobal::getMouseDragDelta)
		    .addFunction("getMousePos", &IMGUIGlobal::getMousePos)
		    .addFunction("isMouseHoveringRect", &IMGUIGlobal::isMouseHoveringRect)
		    // ---------

		    // DRAG DROP ----
		    .addFunction("beginDragDropSource", &IMGUIGlobal::beginDragDropSource)
		    .addFunction("setDragDropPayload", &IMGUIGlobal::setDragDropPayload)
		    .addFunction("endDragDropSource", &IMGUIGlobal::endDragDropSource)
		    .addFunction("beginDragDropTarget", &IMGUIGlobal::beginDragDropTarget)
		    .addFunction("acceptDragDropPayload", &IMGUIGlobal::acceptDragDropPayload)
		    .addFunction("endDragDropTarget", &IMGUIGlobal::endDragDropTarget)
		    // ---------

		    // DRAW LISTS ----
		    .addFunction("getWindowDrawList", &IMGUIGlobal::getWindowDrawList)
		    .addFunction("getForegroundDrawList", &IMGUIGlobal::getForegroundDrawList)
		    .addFunction("getBackgroundDrawList", &IMGUIGlobal::getBackgroundDrawList)
		    // ---------

		    // UTILS ----
		    .addFunction("getIO", &IMGUIGlobal::getIO)
		    .addFunction("getTime", &IMGUIGlobal::getTime)
		    .addFunction("getFrameCount", &IMGUIGlobal::getFrameCount)
		    // ---------

		    .endNamespace();
	}
} // namespace rawrbox