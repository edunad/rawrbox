#ifdef RAWRBOX_SCRIPTING
	#include <rawrbox/imgui/scripting/plugin.hpp>
	#include <rawrbox/scripting/utils/lua.hpp>
	#include <rawrbox/scripting/wrappers/math/color.hpp>
	#include <rawrbox/scripting/wrappers/math/vector2.hpp>
	#include <rawrbox/utils/i18n.hpp>

	#include <catch2/catch_test_macros.hpp>

	#include <imgui.h>
	#include <imgui_internal.h>

	#ifdef RAWRBOX_IMGUI_IMPLOT
		#include <implot.h>
	#endif

	#include <string>

namespace rawrbox {
	static lua_State* newIMGUIState() {
		lua_State* L = luaL_newstate();
		luaL_openlibs(L);

		rawrbox::Vector2Wrapper::registerLua(L);
		rawrbox::ColorWrapper::registerLua(L);

		rawrbox::IMGUIPlugin plugin = {};
		plugin.registerTypes(L);
		plugin.registerGlobal(L);
		plugin.loadLibraries(L);
		return L;
	}

	static luabridge::LuaRef runIMGUIScript(lua_State* L, const std::string& script) {
		rawrbox::LuaUtils::compileAndLoadScript(L, "test", script);
		return luabridge::getGlobal(L, "RESULT");
	}
} // namespace rawrbox

TEST_CASE("IMGUIGlobal should behave as expected", "[rawrbox::IMGUIGlobal]") {
	ImGui::CreateContext();

	ImGui::GetIO().IniFilename = nullptr;
	ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
	ImGui::GetIO().DisplaySize = {800.F, 600.F};
	ImGui::GetIO().DeltaTime = 1.F / 60.F;

	#ifdef RAWRBOX_IMGUI_IMPLOT
	ImPlot::CreateContext();
	#endif

	lua_State* L = rawrbox::newIMGUIState();
	ImGui::NewFrame();
	ImGui::Begin("test");

	SECTION("rawrbox::IMGUIGlobal::checkbox returns whether it changed and its value") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "local changed, value = imgui.checkbox('check', true); RESULT = { changed, value }");

		REQUIRE(result[1].unsafe_cast<bool>() == false);
		REQUIRE(result[2].unsafe_cast<bool>() == true);
	}

	SECTION("rawrbox::IMGUIGlobal::inputText returns whether it changed and its text") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "local changed, text = imgui.inputText('input', 'hello'); RESULT = { changed, text }");

		REQUIRE(result[1].unsafe_cast<bool>() == false);
		REQUIRE(result[2].unsafe_cast<std::string>() == "hello");
	}

	SECTION("rawrbox::IMGUIGlobal::beginWindow returns whether it is visible and open") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "local visible, open = imgui.beginWindow('window', true); imgui.endWindow(); RESULT = { visible, open }");

		REQUIRE(result[1].unsafe_cast<bool>() == true);
		REQUIRE(result[2].unsafe_cast<bool>() == true);
	}

	SECTION("rawrbox::IMGUIGlobal::resolve translates the key before a label's ##id") {
		rawrbox::I18N::addToLanguagePack("imgui-spec", "en", {{"label", "Translated"}});
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "imgui.button('#imgui-spec:label##id'); RESULT = imgui.calcTextSize('#imgui-spec:label').x");

		REQUIRE(ImGui::GetItemID() == ImGui::GetID("Translated##id"));
		REQUIRE(result.unsafe_cast<float>() == ImGui::CalcTextSize("Translated").x);
	}

	SECTION("rawrbox::IMGUIGlobal::pushID accepts strings and integers") {
		REQUIRE_NOTHROW(rawrbox::runIMGUIScript(L, "imgui.pushID('name'); imgui.pushID(4); imgui.popID(); imgui.popID()"));
		REQUIRE_THROWS(rawrbox::runIMGUIScript(L, "imgui.pushID(true)"));
	}

	SECTION("rawrbox::IMGUIGlobal::beginTable opens an ImGui table") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "RESULT = imgui.beginTable('table', 2); if RESULT then imgui.tableNextRow(); imgui.tableNextColumn(); imgui.text('cell'); imgui.endTable() end");

		REQUIRE(result.unsafe_cast<bool>() == true);
		REQUIRE(ImGui::GetCurrentTable() == nullptr);
	}

	SECTION("rawrbox::IMGUIGlobal::getWindowDrawList returns the window's ImDrawList") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "local list = imgui.getWindowDrawList(); list:addLine(Vector2(0, 0), Vector2(10, 10), Color(1, 1, 1, 1)); list:pathClear(); RESULT = list.flags");

		REQUIRE(result.unsafe_cast<int>() == ImGui::GetWindowDrawList()->Flags);
	}

	SECTION("rawrbox::IMGUIGlobal::registerLua lets ImGuiListClipper step over the visible items") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "local clipper = ImGuiListClipper(); clipper:begin(10); local rows = 0; while clipper:step() do for row = clipper.displayStart, clipper.displayEnd - 1 do imgui.text(tostring(row)); rows += 1 end end; RESULT = { rows, clipper.itemsCount }");

		REQUIRE(result[1].unsafe_cast<int>() > 0);
		REQUIRE(result[2].unsafe_cast<int>() == -1);
	}

	SECTION("rawrbox::IMGUIPlugin::loadLibraries loads enums that match the ImGui flags") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "RESULT = { IMGUI.WINDOW_FLAGS.NO_NAV, IMGUI.WINDOW_FLAGS.NO_DECORATION, IMGUI.TABLE_FLAGS.BORDERS, IMGUI.HOVERED_FLAGS.RECT_ONLY, IMGUI.POPUP_FLAGS.MOUSE_BUTTON_RIGHT }");

		REQUIRE(result[1].unsafe_cast<int>() == ImGuiWindowFlags_NoNav);
		REQUIRE(result[2].unsafe_cast<int>() == ImGuiWindowFlags_NoDecoration);
		REQUIRE(result[3].unsafe_cast<int>() == ImGuiTableFlags_Borders);
		REQUIRE(result[4].unsafe_cast<int>() == ImGuiHoveredFlags_RectOnly);
		REQUIRE(result[5].unsafe_cast<int>() == ImGuiPopupFlags_MouseButtonRight);
	}

	#ifdef RAWRBOX_IMGUI_IMPLOT
	SECTION("rawrbox::IMPLOTGlobal::plotLine and plotLineXY draw lines with a spec") {
		REQUIRE_NOTHROW(rawrbox::runIMGUIScript(L, "local spec = ImPlotSpec(); spec.lineColor = Color(1, 0, 0, 1); spec.lineWeight = 2; if implot.beginPlot('plot') then implot.plotLine('values', { 1, 2, 3 }); implot.plotLine('scaled', { 1, 2, 3 }, 0.5, 1, spec); implot.plotLineXY('points', { 0, 1 }, { 2, 3 }, spec); implot.endPlot() end"));
		REQUIRE_THROWS(rawrbox::runIMGUIScript(L, "implot.plotLine('wrong', 'not a list')"));
	}

	SECTION("rawrbox::IMPLOTGlobal::registerLua gives ImPlotSpec the ImPlot defaults") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "local spec = ImPlotSpec(); spec.fillAlpha = 0.5; spec.marker = IMPLOT.MARKER.CIRCLE; spec.fillColor = Color(0, 1, 0, 1); RESULT = { spec.lineWeight, spec.fillAlpha, spec.marker, spec.fillColor.g }");

		REQUIRE(result[1].unsafe_cast<float>() == 1.F);
		REQUIRE(result[2].unsafe_cast<float>() == 0.5F);
		REQUIRE(result[3].unsafe_cast<int>() == ImPlotMarker_Circle);
		REQUIRE(result[4].unsafe_cast<float>() == 1.F);
	}

	SECTION("rawrbox::IMGUIPlugin::loadLibraries loads enums that match the ImPlot flags") {
		const luabridge::LuaRef result = rawrbox::runIMGUIScript(L, "RESULT = { IMPLOT.FLAGS.CANVAS_ONLY, IMPLOT.LOCATION.NORTH_WEST }");

		REQUIRE(result[1].unsafe_cast<int>() == ImPlotFlags_CanvasOnly);
		REQUIRE(result[2].unsafe_cast<int>() == ImPlotLocation_NorthWest);
	}
	#endif

	ImGui::End();
	ImGui::EndFrame();

	lua_close(L);
	#ifdef RAWRBOX_IMGUI_IMPLOT
	ImPlot::DestroyContext();
	#endif
	ImGui::DestroyContext();
}
#endif