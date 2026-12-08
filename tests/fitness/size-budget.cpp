#include "doctest.h"
#include "size-budget-allowlist.h"
#include "source-tree.h"

#include <set>

static std::map<std::string, int> measure_file_sizes(const std::vector<Source_File> &files) {
	std::map<std::string, int> sizes;
	for (const Source_File &file : files) {
		sizes[file.relative_path] = (int)file.lines.size();
	}
	return sizes;
}

// Keys are "path:name"; a repeated name in one file (overloads) gets a "#2", "#3" suffix.
static std::map<std::string, int> measure_function_sizes(const std::vector<Source_File> &files) {
	std::map<std::string, int> sizes;
	for (const Source_File &file : files) {
		std::map<std::string, int> occurrences;
		for (const Function_Extent &function : find_function_extents(file)) {
			int occurrence = ++occurrences[function.name];
			std::string suffix = occurrence > 1 ? "#" + std::to_string(occurrence) : "";
			sizes[file.relative_path + ":" + function.name + suffix] = function.line_count;
		}
	}
	return sizes;
}

static void check_against_budget(const std::map<std::string, int> &measured,
	const std::map<std::string, int> &allowlist, int limit) {
	for (const auto &[key, size] : measured) {
		auto listed = allowlist.find(key);
		if (listed == allowlist.end()) {
			INFO("{\"", key, "\", ", size, "},");
			CHECK_MESSAGE(size <= limit, "new entry over the limit of ", limit);
			continue;
		}
		INFO(key, ": recorded ", listed->second, ", measured ", size);
		CHECK_MESSAGE(size <= listed->second, "grew past its recorded size: shrink it, never raise the entry");
		CHECK_MESSAGE(size >= listed->second, "shrank: lower the recorded size in the same change");
		CHECK_MESSAGE(size > limit, "dropped under the limit of ", limit, ": remove the entry");
	}
	for (const auto &[key, recorded] : allowlist) {
		CHECK_MESSAGE(measured.count(key) == 1, key, " is listed but no longer exists: remove the entry");
	}
}

TEST_CASE("every source file stays within the file size budget") {
	std::vector<Source_File> files = read_source_tree();
	REQUIRE_FALSE(files.empty());
	std::map<std::string, int> sizes = measure_file_sizes(files);
	check_against_budget(sizes, FILES_OVER_BUDGET, FILE_LINE_LIMIT);
}

TEST_CASE("every function stays within the function size budget") {
	std::vector<Source_File> files = read_source_tree();
	REQUIRE_FALSE(files.empty());
	std::map<std::string, int> sizes = measure_function_sizes(files);
	check_against_budget(sizes, FUNCTIONS_OVER_BUDGET, FUNCTION_LINE_LIMIT);
}
