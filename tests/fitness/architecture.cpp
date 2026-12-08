#include "doctest.h"
#include "source-tree.h"

#include <algorithm>
#include <map>
#include <regex>

// D1: a folder may include from its own layer and below. Root headers and res/ files are resources.
static const std::map<std::string, int> LAYER_RANK = {
	{"util", 0}, {"io", 1}, {"model", 2}, {"widgets", 3}, {"windows", 4}, {"app", 5},
};
// D2: the only FLTK headers model/ may include.
static const char *const MODEL_FLTK_HEADERS[] = {"FL/fl_types.h", "FL/fl_utf8.h", "FL/filename.H"};
static const std::string RESOURCE_FOLDER = "";

struct Include_Edge {
	std::string decision;
	std::string file;
	std::string header;
	bool operator==(const Include_Edge &other) const {
		return decision == other.decision && file == other.file && header == other.header;
	}
};

static std::vector<Include_Edge> &known_breaks() {
	static std::vector<Include_Edge> breaks;
	return breaks;
}

static bool register_known_break(const char *decision, const char *file, const char *header) {
	known_breaks().push_back({decision, file, header});
	return true;
}

static std::map<std::string, std::string> folder_by_header_name(const std::vector<Source_File> &files) {
	std::map<std::string, std::string> folders;
	for (const Source_File &file : files) {
		std::string name = file.relative_path.substr(file.relative_path.find_last_of('/') + 1);
		folders[name] = file.folder;
	}
	return folders;
}

static std::vector<Include_Edge> find_boundary_violations(const std::vector<Source_File> &files) {
	static const std::regex quoted_include(R"(^\s*#\s*include\s*"([^"]+)\")");
	static const std::regex fltk_include(R"(^\s*#\s*include\s*<(FL/[^>]+)>)");
	std::map<std::string, std::string> header_folders = folder_by_header_name(files);
	std::vector<Include_Edge> violations;
	for (const Source_File &file : files) {
		if (file.folder == RESOURCE_FOLDER) { continue; }
		int source_rank = LAYER_RANK.at(file.folder);
		for (const std::string &line : file.lines) {
			std::smatch match;
			if (std::regex_search(line, match, quoted_include)) {
				auto target = header_folders.find(match[1]);
				bool is_resource = target == header_folders.end() || target->second == RESOURCE_FOLDER;
				if (!is_resource && LAYER_RANK.at(target->second) > source_rank) {
					violations.push_back({"D1", file.relative_path, match[1]});
				}
			}
			else if (file.folder == "model" && std::regex_search(line, match, fltk_include)) {
				bool allowed = std::find(std::begin(MODEL_FLTK_HEADERS), std::end(MODEL_FLTK_HEADERS), match[1].str()) != std::end(MODEL_FLTK_HEADERS);
				if (!allowed) { violations.push_back({"D2", file.relative_path, match[1]}); }
			}
		}
	}
	return violations;
}

static bool violation_exists(const Include_Edge &edge) {
	std::vector<Source_File> files = read_source_tree();
	std::vector<Include_Edge> violations = find_boundary_violations(files);
	return std::find(violations.begin(), violations.end(), edge) != violations.end();
}

TEST_CASE("no include crosses a layer upward (D1) or brings FLTK UI into the model (D2) beyond the known breaks") {
	std::vector<Source_File> files = read_source_tree();
	REQUIRE_FALSE(files.empty());
	for (const Include_Edge &violation : find_boundary_violations(files)) {
		bool known = std::find(known_breaks().begin(), known_breaks().end(), violation) != known_breaks().end();
		INFO("KNOWN_BREAK(\"", violation.decision, "\", \"", violation.file, "\", \"", violation.header, "\")");
		CHECK_MESSAGE(known, "new boundary violation");
	}
}

// Each break that existed when D1/D2 were recorded. The test is a strict expected failure: it
// fails (and so passes) while the include is there, and passes (and so fails) once a step removes
// it, at which point the step deletes its line here.
#define KNOWN_BREAK(decision, file, header) \
	static bool DOCTEST_ANONYMOUS(KNOWN_BREAK_REGISTERED_) = register_known_break(decision, file, header); \
	TEST_CASE(decision " known break: " file " includes " header * doctest::should_fail()) { \
		Include_Edge edge{decision, file, header}; \
		CHECK_FALSE(violation_exists(edge)); \
	}

KNOWN_BREAK("D1", "model/event.cpp", "main-window.h")
KNOWN_BREAK("D1", "model/map.h", "map-buttons.h")
KNOWN_BREAK("D1", "widgets/map-buttons.cpp", "block-window.h")
KNOWN_BREAK("D1", "widgets/map-buttons.cpp", "main-window.h")
KNOWN_BREAK("D1", "widgets/ruler.cpp", "main-window.h")
KNOWN_BREAK("D1", "windows/scratch-window.cpp", "main-window.h")
KNOWN_BREAK("D2", "model/colors.cpp", "FL/Fl.H")
KNOWN_BREAK("D2", "model/colors.h", "FL/Enumerations.H")
KNOWN_BREAK("D2", "model/event.cpp", "FL/fl_draw.H")
KNOWN_BREAK("D2", "model/event.cpp", "FL/Fl_PNG_Image.H")
KNOWN_BREAK("D2", "model/event.h", "FL/Fl_Box.H")
KNOWN_BREAK("D2", "model/image.cpp", "FL/fl_draw.H")
KNOWN_BREAK("D2", "model/image.cpp", "FL/Fl.H")
KNOWN_BREAK("D2", "model/image.h", "FL/Fl_RGB_Image.H")
KNOWN_BREAK("D2", "model/metatileset.cpp", "FL/fl_draw.H")
KNOWN_BREAK("D2", "model/tile.cpp", "FL/fl_draw.H")
KNOWN_BREAK("D2", "model/tile.cpp", "FL/Fl_PNG_Image.H")
KNOWN_BREAK("D2", "model/tiled-image.cpp", "FL/Fl_PNG_Image.H")
KNOWN_BREAK("D2", "model/tiled-image.h", "FL/fl_ask.H")
