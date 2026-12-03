#pragma once
#ifdef RAWRBOX_IMGUI_IMPLOT
	#include <rawrbox/math/color.hpp>
	#include <rawrbox/math/vector2.hpp>
	#include <rawrbox/scripting/utils/lua.hpp>

	#include <implot.h>

	#include <optional>
	#include <string>
	#include <vector>

namespace rawrbox {
	class IMPLOTGlobal {
	public:
		// PLOTS ----
		static bool beginPlot(const std::string& title, std::optional<rawrbox::Vector2f> size, std::optional<int> flags);
		static void endPlot();
		// ---------

		// SETUP ----
		static void setupAxis(int axis, std::optional<std::string> label, std::optional<int> flags);
		static void setupAxisLimits(int axis, double min, double max, std::optional<int> cond);
		static void setupAxisTicks(int axis, const std::vector<double>& values, std::optional<std::vector<std::string>> labels, std::optional<bool> keepDefault);
		static void setupAxes(std::optional<std::string> xLabel, std::optional<std::string> yLabel, std::optional<int> xFlags, std::optional<int> yFlags);
		static void setupAxesLimits(double xMin, double xMax, double yMin, double yMax, std::optional<int> cond);
		static void setupLegend(int location, std::optional<int> flags);
		static void setupFinish();
		static void setNextAxesToFit();
		// ---------

		// ITEMS ----
		static void plotLine(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec);
		static void plotLineXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec);
		static void plotScatter(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec);
		static void plotScatterXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec);
		static void plotStairs(const std::string& label, const std::vector<double>& values, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec);
		static void plotStairsXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, const ImPlotSpec* spec);
		static void plotShaded(const std::string& label, const std::vector<double>& values, std::optional<double> yref, std::optional<double> xscale, std::optional<double> xstart, const ImPlotSpec* spec);
		static void plotShadedXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, std::optional<double> yref, const ImPlotSpec* spec);
		static void plotBars(const std::string& label, const std::vector<double>& values, std::optional<double> barSize, std::optional<double> shift, const ImPlotSpec* spec);
		static void plotBarsXY(const std::string& label, const std::vector<double>& xs, const std::vector<double>& ys, double barSize, const ImPlotSpec* spec);
		static void plotInfLines(const std::string& label, const std::vector<double>& values, const ImPlotSpec* spec);
		static void plotText(const std::string& text, double x, double y, std::optional<rawrbox::Vector2f> offset, const ImPlotSpec* spec);
		static void plotDummy(const std::string& label, const ImPlotSpec* spec);
		// ---------

		// UTILS ----
		[[nodiscard]] static bool isPlotHovered();
		[[nodiscard]] static rawrbox::Vector2f getPlotMousePos();
		[[nodiscard]] static rawrbox::Vector2f getPlotPos();
		[[nodiscard]] static rawrbox::Vector2f getPlotSize();
		// ---------

		static void registerLua(lua_State* L);
	};
} // namespace rawrbox
#endif
