#include <rawrbox/utils/json.hpp>
#include <rawrbox/utils/string.hpp>

#include <fmt/format.h>

namespace rawrbox {
	std::vector<rawrbox::JSONDiff> JSONUtils::diff(const glz::generic& a, const glz::generic& b, const std::string& path) {
		std::vector<rawrbox::JSONDiff> diffs = {};

		if (a.holds<glz::generic::array_t>() && b.holds<glz::generic::array_t>()) {
			const glz::generic::array_t& arrA = a.get<glz::generic::array_t>();
			const glz::generic::array_t& arrB = b.get<glz::generic::array_t>();

			// Diffs
			const size_t minSize = std::min(arrA.size(), arrB.size());
			for (size_t i = 0; i < minSize; ++i) {
				std::vector<rawrbox::JSONDiff> subDiffs = JSONUtils::diff(arrA[i], arrB[i], fmt::format("{}/{}", path, std::to_string(i)));
				diffs.insert(diffs.end(), subDiffs.begin(), subDiffs.end());
			}

			// REMOVE
			if (arrA.size() > arrB.size()) {
				for (size_t i = arrB.size(); i < arrA.size(); ++i) {
					diffs.emplace_back(rawrbox::JSONDiffOp::REMOVE, fmt::format("{}/{}", path, std::to_string(i)), glz::generic::null_t());
				}
			}

			// ADD
			if (arrB.size() > arrA.size()) {
				for (size_t i = arrA.size(); i < arrB.size(); ++i) {
					diffs.emplace_back(rawrbox::JSONDiffOp::ADD, fmt::format("{}/{}", path, std::to_string(i)), arrB[i]);
				}
			}
		} else if (a.holds<glz::generic::object_t>() && b.holds<glz::generic::object_t>()) {
			const glz::generic::object_t& objA = a.get<glz::generic::object_t>();
			const glz::generic::object_t& objB = b.get<glz::generic::object_t>();

			for (const auto& [key, valueA] : objA) {
				std::string jsonPath = fmt::format("{}/{}", path, key);

				if (objB.contains(key)) {
					const glz::generic& valueB = objB.at(key);
					std::vector<rawrbox::JSONDiff> subDiffs = JSONUtils::diff(valueA, valueB, jsonPath);
					diffs.insert(diffs.end(), subDiffs.begin(), subDiffs.end());
				} else {
					diffs.emplace_back(rawrbox::JSONDiffOp::REMOVE, jsonPath, glz::generic::null_t());
				}
			}

			for (const auto& [key, valueB] : objB) {
				if (!objA.contains(key)) {
					diffs.emplace_back(rawrbox::JSONDiffOp::ADD, fmt::format("{}/{}", path, key), valueB);
				}
			}
		} else { // root
			JSONUtils::compareAndDiff<double>(a, b, path, diffs);
			JSONUtils::compareAndDiff<std::string>(a, b, path, diffs);
			JSONUtils::compareAndDiff<bool>(a, b, path, diffs);
		}

		return diffs;
	}

	void JSONUtils::patch(glz::generic& json, const std::vector<rawrbox::JSONDiff>& diffs) {
		for (const rawrbox::JSONDiff& diff : diffs) {
			glz::generic* current = &json;

			std::vector<std::string> segments = rawrbox::StrUtils::split(diff.path, '/', true);
			for (std::string& segment : segments) {
				if (segment.empty()) continue;

				// Check if the segment is an array index
				if (rawrbox::StrUtils::isNumeric(segment)) {
					size_t index = std::stoi(segment);
					if (!current->holds<glz::generic::array_t>()) *current = glz::generic::array_t{};

					glz::generic::array_t& array = current->get<glz::generic::array_t>();
					if (index >= array.size()) array.resize(index + 1);
					current = &array[index];

				} else {
					current = &current->at(segment);
				}
			}

			if (diff.op == rawrbox::JSONDiffOp::REPLACE || diff.op == rawrbox::JSONDiffOp::ADD) {
				*current = diff.value;
			} else if (diff.op == rawrbox::JSONDiffOp::REMOVE) {
				if (current->holds<glz::generic::object_t>()) { // object
					glz::generic::object_t& object = current->get<glz::generic::object_t>();
					object.erase(segments.back());
				} else if (current->holds<glz::generic::array_t>()) { // array
					glz::generic::array_t& array = current->get<glz::generic::array_t>();
					array.erase(array.begin() + std::stoi(segments.back()));
				} else { // double, string, etc on root
					if (json.holds<glz::generic::object_t>()) {
						glz::generic::object_t& object = json.get<glz::generic::object_t>();
						object.erase(segments.back());
					} else if (json.holds<glz::generic::array_t>()) {
						glz::generic::array_t& array = json.get<glz::generic::array_t>();
						array.erase(array.begin() + std::stoi(segments.back()));
					}
				}
			}
		}
	}
} // namespace rawrbox