#ifdef RAWRBOX_IMGUI_IMPLOT
	#include <rawrbox/imgui/scripting/global/implot.hpp>

	#include <LuaBridge/Vector.h>

	#include <algorithm>

namespace rawrbox {
	// PLOTS ----
	bool IMPLOTGlobal::beginPlot(const std::string& title, std::optional<rawrbox::Vector2f> size, std::optional<int> flags) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{-1.F, 0.F});
		return ImPlot::BeginPlot(title.c_str(), {extent.x, extent.y}, flags.value_or(ImPlotFlags_None));
	}

	void IMPLOTGlobal::endPlot() { ImPlot::EndPlot(); }
	// ---------

	// SETUP ----
	void IMPLOTGlobal::setupAxis(int axis, std::optional<std::string> label, std::optional<int> flags) { ImPlot::SetupAxis(axis, label.has_value() ? label->c_str() : nullptr, flags.value_or(ImPlotAxisFlags_None)); }
	void IMPLOTGlobal::setupAxisLimits(int axis, double min, double max, std::optional<int> cond) { ImPlot::SetupAxisLimits(axis, min, max, cond.value_or(ImPlotCond_Once)); }

	void IMPLOTGlobal::setupAxisTicks(int axis, const std::vector<double>& values, std::optional<std::vector<std::string>> labels, std::optional<bool> keepDefault) {
		if (!labels.has_value()) {
			ImPlot::SetupAxisTicks(axis, values.data(), static_cast<int>(values.size()), nullptr, keepDefault.value_or(false));
			return;
		}

		std::vector<const char*> names = {};
		names.reserve(labels->size());
		for (const std::string& label : labels.value()) {
			names.push_back(label.c_str());
		}

		ImPlot::SetupAxisTicks(axis, values.data(), static_cast<int>(std::min(values.size(), names.size())), names.data(), keepDefault.value_or(false));
	}

	void IMPLOTGlobal::setupAxes(std::optional<std::string> xLabel, std::optional<std::string> yLabel, std::optional<int> xFlags, std::optional<int> yFlags) {
		ImPlot::SetupAxes(xLabel.has_value() ? xLabel->c_str() : nullptr, yLabel.has_value() ? yLabel->c_str() : nullptr, xFlags.value_or(ImPlotAxisFlags_None), yFlags.value_or(ImPlotAxisFlags_None));
	}

	void IMPLOTGlobal::setupAxesLimits(double xMin, double xMax, double yMin, double yMax, std::optional<int> cond) { ImPlot::SetupAxesLimits(xMin, xMax, yMin, yMax, cond.value_or(ImPlotCond_Once)); }
	void IMPLOTGlobal::setupLegend(int location, std::optional<int> flags) { ImPlot::SetupLegend(location, flags.value_or(ImPlotLegendFlags_None)); }
	void IMPLOTGlobal::setupFinish() { ImPlot::SetupFinish(); }
	void IMPLOTGlobal::setNextAxesToFit() { ImPlot::SetNextAxesToFit(); }
	// ---------

	// ITEMS ----
	void IMPLOTGlobal::plotLine(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotLine(label.c_str(), values.data(), static_cast<int>(values.size()), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotLineXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec) {
		ImPlot::PlotLine(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotScatter(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotScatter(label.c_str(), values.data(), static_cast<int>(values.size()), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotScatterXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec) {
		ImPlot::PlotScatter(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotStairs(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotStairs(label.c_str(), values.data(), static_cast<int>(values.size()), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotStairsXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec) {
		ImPlot::PlotStairs(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotShaded(const std::string& label, const std::vector<double>& values, std::optional<double> yref, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotShaded(label.c_str(), values.data(), static_cast<int>(values.size()), yref.value_or(0.0), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotShadedXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, std::optional<double> yref, const ImPlotSpec* spec) {
		ImPlot::PlotShaded(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), yref.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotBars(const std::string& label, const std::vector<double>& values, std::optional<double> barSize, std::optional<double> shift, const ImPlotSpec* spec) {
		ImPlot::PlotBars(label.c_str(), values.data(), static_cast<int>(values.size()), barSize.value_or(0.67), shift.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotBarsXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, double barSize, const ImPlotSpec* spec) {
		ImPlot::PlotBars(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), barSize, spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotInfLines(const std::string& label, const std::vector<double>& values, const ImPlotSpec* spec) {
		ImPlot::PlotInfLines(label.c_str(), values.data(), static_cast<int>(values.size()), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotText(const std::string& text, double x, double y, std::optional<rawrbox::Vector2f> offset, const ImPlotSpec* spec) {
		const rawrbox::Vector2f pixels = offset.value_or(rawrbox::Vector2f{0.F, 0.F});
		ImPlot::PlotText(text.c_str(), x, y, {pixels.x, pixels.y}, spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTGlobal::plotDummy(const std::string& label, const ImPlotSpec* spec) { ImPlot::PlotDummy(label.c_str(), spec != nullptr ? *spec : ImPlotSpec{}); }
	// ---------

	// UTILS ----
	bool IMPLOTGlobal::isPlotHovered() { return ImPlot::IsPlotHovered(); }

	rawrbox::Vector2f IMPLOTGlobal::getPlotMousePos() {
		const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
		return {static_cast<float>(mouse.x), static_cast<float>(mouse.y)};
	}

	rawrbox::Vector2f IMPLOTGlobal::getPlotPos() {
		const ImVec2 pos = ImPlot::GetPlotPos();
		return {pos.x, pos.y};
	}

	rawrbox::Vector2f IMPLOTGlobal::getPlotSize() {
		const ImVec2 size = ImPlot::GetPlotSize();
		return {size.x, size.y};
	}
	// ---------

	void IMPLOTGlobal::registerLua(lua_State* L) {
		luabridge::getGlobalNamespace(L)
		    .beginClass<ImPlotSpec>("ImPlotSpec")
		    .addConstructor<void (*)()>()

		    // COLORS ----
		    .addProperty("lineColor", +[](const ImPlotSpec* spec) { return rawrbox::Colorf{spec->LineColor.x, spec->LineColor.y, spec->LineColor.z, spec->LineColor.w}; }, +[](ImPlotSpec* spec, const rawrbox::Colorf& color) { spec->LineColor = {color.r, color.g, color.b, color.a}; })
		    .addProperty("fillColor", +[](const ImPlotSpec* spec) { return rawrbox::Colorf{spec->FillColor.x, spec->FillColor.y, spec->FillColor.z, spec->FillColor.w}; }, +[](ImPlotSpec* spec, const rawrbox::Colorf& color) { spec->FillColor = {color.r, color.g, color.b, color.a}; })
		    .addProperty("markerLineColor", +[](const ImPlotSpec* spec) { return rawrbox::Colorf{spec->MarkerLineColor.x, spec->MarkerLineColor.y, spec->MarkerLineColor.z, spec->MarkerLineColor.w}; }, +[](ImPlotSpec* spec, const rawrbox::Colorf& color) { spec->MarkerLineColor = {color.r, color.g, color.b, color.a}; })
		    .addProperty("markerFillColor", +[](const ImPlotSpec* spec) { return rawrbox::Colorf{spec->MarkerFillColor.x, spec->MarkerFillColor.y, spec->MarkerFillColor.z, spec->MarkerFillColor.w}; }, +[](ImPlotSpec* spec, const rawrbox::Colorf& color) { spec->MarkerFillColor = {color.r, color.g, color.b, color.a}; })
		    // ---------

		    // SIZES ----
		    .addProperty("lineWeight", &ImPlotSpec::LineWeight, &ImPlotSpec::LineWeight)
		    .addProperty("fillAlpha", &ImPlotSpec::FillAlpha, &ImPlotSpec::FillAlpha)
		    .addProperty("markerSize", &ImPlotSpec::MarkerSize, &ImPlotSpec::MarkerSize)
		    .addProperty("size", &ImPlotSpec::Size, &ImPlotSpec::Size)
		    // ---------

		    // OPTIONS ----
		    .addProperty("marker", &ImPlotSpec::Marker, &ImPlotSpec::Marker)
		    .addProperty("flags", &ImPlotSpec::Flags, &ImPlotSpec::Flags)
		    // ---------

		    .endClass()

		    .beginNamespace("implot", {})

		    // PLOTS ----
		    .addFunction("beginPlot", &IMPLOTGlobal::beginPlot)
		    .addFunction("endPlot", &IMPLOTGlobal::endPlot)
		    // ---------

		    // SETUP ----
		    .addFunction("setupAxis", &IMPLOTGlobal::setupAxis)
		    .addFunction("setupAxisLimits", &IMPLOTGlobal::setupAxisLimits)
		    .addFunction("setupAxisTicks", &IMPLOTGlobal::setupAxisTicks)
		    .addFunction("setupAxes", &IMPLOTGlobal::setupAxes)
		    .addFunction("setupAxesLimits", &IMPLOTGlobal::setupAxesLimits)
		    .addFunction("setupLegend", &IMPLOTGlobal::setupLegend)
		    .addFunction("setupFinish", &IMPLOTGlobal::setupFinish)
		    .addFunction("setNextAxesToFit", &IMPLOTGlobal::setNextAxesToFit)
		    // ---------

		    // ITEMS ----
		    .addFunction("plotLine", &IMPLOTGlobal::plotLine)
		    .addFunction("plotLineXY", &IMPLOTGlobal::plotLineXY)
		    .addFunction("plotScatter", &IMPLOTGlobal::plotScatter)
		    .addFunction("plotScatterXY", &IMPLOTGlobal::plotScatterXY)
		    .addFunction("plotStairs", &IMPLOTGlobal::plotStairs)
		    .addFunction("plotStairsXY", &IMPLOTGlobal::plotStairsXY)
		    .addFunction("plotShaded", &IMPLOTGlobal::plotShaded)
		    .addFunction("plotShadedXY", &IMPLOTGlobal::plotShadedXY)
		    .addFunction("plotBars", &IMPLOTGlobal::plotBars)
		    .addFunction("plotBarsXY", &IMPLOTGlobal::plotBarsXY)
		    .addFunction("plotInfLines", &IMPLOTGlobal::plotInfLines)
		    .addFunction("plotText", &IMPLOTGlobal::plotText)
		    .addFunction("plotDummy", &IMPLOTGlobal::plotDummy)
		    // ---------

		    // UTILS ----
		    .addFunction("isPlotHovered", &IMPLOTGlobal::isPlotHovered)
		    .addFunction("getPlotMousePos", &IMPLOTGlobal::getPlotMousePos)
		    .addFunction("getPlotPos", &IMPLOTGlobal::getPlotPos)
		    .addFunction("getPlotSize", &IMPLOTGlobal::getPlotSize)
		    // ---------

		    .endNamespace();
	}
} // namespace rawrbox
#endif
