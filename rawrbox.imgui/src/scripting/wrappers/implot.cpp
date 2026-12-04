#ifdef RAWRBOX_IMGUI_IMPLOT
	#include <rawrbox/imgui/scripting/wrappers/implot.hpp>

	#include <LuaBridge/Vector.h>

	#include <algorithm>

namespace rawrbox {
	// PLOTS ----
	bool IMPLOTWrapper::beginPlot(const std::string& title, std::optional<rawrbox::Vector2f> size, std::optional<int> flags) {
		const rawrbox::Vector2f extent = size.value_or(rawrbox::Vector2f{-1.F, 0.F});
		return ImPlot::BeginPlot(title.c_str(), {extent.x, extent.y}, flags.value_or(ImPlotFlags_None));
	}

	void IMPLOTWrapper::endPlot() { ImPlot::EndPlot(); }
	// ---------

	// SETUP ----
	void IMPLOTWrapper::setupAxis(int axis, std::optional<std::string> label, std::optional<int> flags) { ImPlot::SetupAxis(axis, label.has_value() ? label->c_str() : nullptr, flags.value_or(ImPlotAxisFlags_None)); }
	void IMPLOTWrapper::setupAxisLimits(int axis, double min, double max, std::optional<int> cond) { ImPlot::SetupAxisLimits(axis, min, max, cond.value_or(ImPlotCond_Once)); }

	void IMPLOTWrapper::setupAxisTicks(int axis, const std::vector<double>& values, std::optional<std::vector<std::string>> labels, std::optional<bool> keepDefault) {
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

	void IMPLOTWrapper::setupAxes(std::optional<std::string> xLabel, std::optional<std::string> yLabel, std::optional<int> xFlags, std::optional<int> yFlags) {
		ImPlot::SetupAxes(xLabel.has_value() ? xLabel->c_str() : nullptr, yLabel.has_value() ? yLabel->c_str() : nullptr, xFlags.value_or(ImPlotAxisFlags_None), yFlags.value_or(ImPlotAxisFlags_None));
	}

	void IMPLOTWrapper::setupAxesLimits(double xMin, double xMax, double yMin, double yMax, std::optional<int> cond) { ImPlot::SetupAxesLimits(xMin, xMax, yMin, yMax, cond.value_or(ImPlotCond_Once)); }
	void IMPLOTWrapper::setupLegend(int location, std::optional<int> flags) { ImPlot::SetupLegend(location, flags.value_or(ImPlotLegendFlags_None)); }
	void IMPLOTWrapper::setupFinish() { ImPlot::SetupFinish(); }
	void IMPLOTWrapper::setNextAxesToFit() { ImPlot::SetNextAxesToFit(); }
	// ---------

	// ITEMS ----
	void IMPLOTWrapper::plotLine(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotLine(label.c_str(), values.data(), static_cast<int>(values.size()), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotLineXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec) {
		ImPlot::PlotLine(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotScatter(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotScatter(label.c_str(), values.data(), static_cast<int>(values.size()), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotScatterXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec) {
		ImPlot::PlotScatter(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotStairs(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotStairs(label.c_str(), values.data(), static_cast<int>(values.size()), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotStairsXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec) {
		ImPlot::PlotStairs(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotShaded(const std::string& label, const std::vector<double>& values, std::optional<double> yref, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec) {
		ImPlot::PlotShaded(label.c_str(), values.data(), static_cast<int>(values.size()), yref.value_or(0.0), xscale.value_or(1.0), xstart.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotShadedXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, std::optional<double> yref, const ImPlotSpec* spec) {
		ImPlot::PlotShaded(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), yref.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotBars(const std::string& label, const std::vector<double>& values, std::optional<double> barSize, std::optional<double> shift, const ImPlotSpec* spec) {
		ImPlot::PlotBars(label.c_str(), values.data(), static_cast<int>(values.size()), barSize.value_or(0.67), shift.value_or(0.0), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotBarsXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, double barSize, const ImPlotSpec* spec) {
		ImPlot::PlotBars(label.c_str(), xs.data(), ys.data(), static_cast<int>(std::min(xs.size(), ys.size())), barSize, spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotInfLines(const std::string& label, const std::vector<double>& values, const ImPlotSpec* spec) {
		ImPlot::PlotInfLines(label.c_str(), values.data(), static_cast<int>(values.size()), spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotText(const std::string& text, double x, double y, std::optional<rawrbox::Vector2f> offset, const ImPlotSpec* spec) {
		const rawrbox::Vector2f pixels = offset.value_or(rawrbox::Vector2f{0.F, 0.F});
		ImPlot::PlotText(text.c_str(), x, y, {pixels.x, pixels.y}, spec != nullptr ? *spec : ImPlotSpec{});
	}

	void IMPLOTWrapper::plotDummy(const std::string& label, const ImPlotSpec* spec) { ImPlot::PlotDummy(label.c_str(), spec != nullptr ? *spec : ImPlotSpec{}); }
	// ---------

	// UTILS ----
	bool IMPLOTWrapper::isPlotHovered() { return ImPlot::IsPlotHovered(); }

	rawrbox::Vector2f IMPLOTWrapper::getPlotMousePos() {
		const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
		return {static_cast<float>(mouse.x), static_cast<float>(mouse.y)};
	}

	rawrbox::Vector2f IMPLOTWrapper::getPlotPos() {
		const ImVec2 pos = ImPlot::GetPlotPos();
		return {pos.x, pos.y};
	}

	rawrbox::Vector2f IMPLOTWrapper::getPlotSize() {
		const ImVec2 size = ImPlot::GetPlotSize();
		return {size.x, size.y};
	}
	// ---------

	void IMPLOTWrapper::registerLua(lua_State* L) {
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
		    .addFunction("beginPlot", &IMPLOTWrapper::beginPlot)
		    .addFunction("endPlot", &IMPLOTWrapper::endPlot)
		    // ---------

		    // SETUP ----
		    .addFunction("setupAxis", &IMPLOTWrapper::setupAxis)
		    .addFunction("setupAxisLimits", &IMPLOTWrapper::setupAxisLimits)
		    .addFunction("setupAxisTicks", &IMPLOTWrapper::setupAxisTicks)
		    .addFunction("setupAxes", &IMPLOTWrapper::setupAxes)
		    .addFunction("setupAxesLimits", &IMPLOTWrapper::setupAxesLimits)
		    .addFunction("setupLegend", &IMPLOTWrapper::setupLegend)
		    .addFunction("setupFinish", &IMPLOTWrapper::setupFinish)
		    .addFunction("setNextAxesToFit", &IMPLOTWrapper::setNextAxesToFit)
		    // ---------

		    // ITEMS ----
		    .addFunction("plotLine", &IMPLOTWrapper::plotLine)
		    .addFunction("plotLineXY", &IMPLOTWrapper::plotLineXY)
		    .addFunction("plotScatter", &IMPLOTWrapper::plotScatter)
		    .addFunction("plotScatterXY", &IMPLOTWrapper::plotScatterXY)
		    .addFunction("plotStairs", &IMPLOTWrapper::plotStairs)
		    .addFunction("plotStairsXY", &IMPLOTWrapper::plotStairsXY)
		    .addFunction("plotShaded", &IMPLOTWrapper::plotShaded)
		    .addFunction("plotShadedXY", &IMPLOTWrapper::plotShadedXY)
		    .addFunction("plotBars", &IMPLOTWrapper::plotBars)
		    .addFunction("plotBarsXY", &IMPLOTWrapper::plotBarsXY)
		    .addFunction("plotInfLines", &IMPLOTWrapper::plotInfLines)
		    .addFunction("plotText", &IMPLOTWrapper::plotText)
		    .addFunction("plotDummy", &IMPLOTWrapper::plotDummy)
		    // ---------

		    // UTILS ----
		    .addFunction("isPlotHovered", &IMPLOTWrapper::isPlotHovered)
		    .addFunction("getPlotMousePos", &IMPLOTWrapper::getPlotMousePos)
		    .addFunction("getPlotPos", &IMPLOTWrapper::getPlotPos)
		    .addFunction("getPlotSize", &IMPLOTWrapper::getPlotSize)
		    // ---------

		    .endNamespace();
	}
} // namespace rawrbox
#endif
