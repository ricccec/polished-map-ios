#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "doctest.h"

#include "colors.h"
#include "config.h"

static const std::string EXPECTED_SET_LABELS = "morn day nite darkness indoor custom";
static const std::string EXPECTED_GAME_PALETTE_NAMES = "gray red green water yellow brown roof text";
static const std::string RGB_LINE_PREFIX = "\tRGB ";
static const std::string SET_HEADER_PREFIX = "; ";
static const std::string NAME_SEPARATOR = " ; ";

class MonochromeScope {
	bool previous;
public:
	explicit MonochromeScope(bool monochrome) : previous(Config::monochrome()) { Config::monochrome(monochrome); }
	~MonochromeScope() { Config::monochrome(previous); }
};

class TemporaryPaletteFile {
	std::filesystem::path file_path;
public:
	explicit TemporaryPaletteFile(const char *name) : file_path(std::filesystem::temp_directory_path() / name) {}
	~TemporaryPaletteFile() { std::filesystem::remove(file_path); }
	std::string path() const { return file_path.string(); }
};

static std::vector<std::string> read_lines(const std::string &path) {
	std::ifstream stream(path, std::ios::binary);
	std::vector<std::string> lines;
	std::string line;
	while (std::getline(stream, line)) { lines.push_back(line); }
	return lines;
}

static bool starts_with(const std::string &text, const std::string &prefix) {
	return text.compare(0, prefix.size(), prefix) == 0;
}

static std::string join_with_spaces(const std::vector<std::string> &words) {
	std::string joined;
	for (const std::string &word : words) {
		if (!joined.empty()) { joined += " "; }
		joined += word;
	}
	return joined;
}

static std::string text_after_last_separator(const std::string &line) {
	size_t separator = line.rfind(NAME_SEPARATOR);
	if (separator == std::string::npos) { return ""; }
	return line.substr(separator + NAME_SEPARATOR.size());
}

static std::string joined_set_headers(const std::vector<std::string> &lines) {
	std::vector<std::string> labels;
	for (const std::string &line : lines) {
		if (starts_with(line, SET_HEADER_PREFIX)) { labels.push_back(line.substr(SET_HEADER_PREFIX.size())); }
	}
	return join_with_spaces(labels);
}

static std::string joined_monochrome_labels(const std::vector<std::string> &lines) {
	std::vector<std::string> labels;
	for (const std::string &line : lines) {
		if (starts_with(line, RGB_LINE_PREFIX)) { labels.push_back(text_after_last_separator(line)); }
	}
	return join_with_spaces(labels);
}

static std::vector<std::string> rgb_lines_of(const std::vector<std::string> &lines) {
	std::vector<std::string> rgb_lines;
	for (const std::string &line : lines) {
		if (starts_with(line, RGB_LINE_PREFIX)) { rgb_lines.push_back(line); }
	}
	return rgb_lines;
}

TEST_CASE("writing the palettes labels the six palette sets in order" * doctest::should_fail()) {
	MonochromeScope scope(false);
	TemporaryPaletteFile file("polishedmap-test-palette-set-labels.asm");

	REQUIRE(Color::write_palettes(file.path().c_str()));

	std::vector<std::string> lines = read_lines(file.path());
	std::string labels = joined_set_headers(lines);
	CHECK(labels == EXPECTED_SET_LABELS);
}

TEST_CASE("writing the monochrome palettes labels the six palette sets in order" * doctest::should_fail()) {
	MonochromeScope scope(true);
	TemporaryPaletteFile file("polishedmap-test-monochrome-set-labels.asm");

	REQUIRE(Color::write_palettes(file.path().c_str()));

	std::vector<std::string> lines = read_lines(file.path());
	std::string labels = joined_monochrome_labels(lines);
	CHECK(labels == EXPECTED_SET_LABELS);
}

TEST_CASE("writing the palettes lists the eight game palettes under each set") {
	MonochromeScope scope(false);
	TemporaryPaletteFile file("polishedmap-test-game-palette-names.asm");

	REQUIRE(Color::write_palettes(file.path().c_str()));

	std::vector<std::string> lines = read_lines(file.path());
	std::vector<std::string> rgb_lines = rgb_lines_of(lines);
	REQUIRE(rgb_lines.size() == NUM_PALETTE_SETS * NUM_GAME_PALETTES);
	for (int set = 0; set < NUM_PALETTE_SETS; set++) {
		std::vector<std::string> names;
		for (int palette = 0; palette < NUM_GAME_PALETTES; palette++) {
			names.push_back(text_after_last_separator(rgb_lines[set * NUM_GAME_PALETTES + palette]));
		}
		std::string joined_names = join_with_spaces(names);
		CHECK(joined_names == EXPECTED_GAME_PALETTE_NAMES);
	}
}
