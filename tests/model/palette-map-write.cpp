#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include <csignal>

#include <sys/wait.h>
#include <unistd.h>

#include "doctest.h"

#include "config.h"
#include "palette-map.h"

static const int CHILD_SUCCESS = 0;
static const int CHILD_FAILURE = 1;
static const int FORK_FAILED_STATUS = -1;
static const int SIGNAL_EXIT_STATUS_BASE = 128;
static const std::string EXPECTED_ONE_TILE_FILE = "\ttilepal 0, GRAY, TEXT\n";

class TileSettingsScope {
	bool previous_allow_256_tiles;
	bool previous_allow_priority;
public:
	TileSettingsScope(bool allow_256_tiles, bool allow_priority) :
		previous_allow_256_tiles(Config::allow_256_tiles()), previous_allow_priority(Config::allow_priority()) {
		Config::allow_256_tiles(allow_256_tiles);
		Config::allow_priority(allow_priority);
	}
	~TileSettingsScope() {
		Config::allow_256_tiles(previous_allow_256_tiles);
		Config::allow_priority(previous_allow_priority);
	}
};

class TemporaryPaletteMapFile {
	std::filesystem::path file_path;
public:
	explicit TemporaryPaletteMapFile(const char *name) : file_path(std::filesystem::temp_directory_path() / name) {}
	~TemporaryPaletteMapFile() { std::filesystem::remove(file_path); }
	std::string path() const { return file_path.string(); }
};

static std::string read_whole_file(const std::string &path) {
	std::ifstream stream(path, std::ios::binary);
	std::ostringstream contents;
	contents << stream.rdbuf();
	return contents.str();
}

static int exit_status_of_child(pid_t child) {
	int wait_status = 0;
	waitpid(child, &wait_status, 0);
	if (WIFSIGNALED(wait_status)) { return SIGNAL_EXIT_STATUS_BASE + WTERMSIG(wait_status); }
	return WEXITSTATUS(wait_status);
}

static int run_writing_all_undefined_map_in_child(const std::string &path) {
	std::cout.flush();
	std::cerr.flush();
	fflush(stdout);
	pid_t child = fork();
	if (child < 0) { return FORK_FAILED_STATUS; }
	if (child == 0) {
		signal(SIGABRT, SIG_DFL);
		Palette_Map palette_map;
		bool written = palette_map.write_palette_map(path.c_str());
		_exit(written ? CHILD_SUCCESS : CHILD_FAILURE);
	}
	return exit_status_of_child(child);
}

TEST_CASE("writing a palette map with every tile undefined does not read before the map" * doctest::should_fail()) {
	TileSettingsScope settings(true, false);
	TemporaryPaletteMapFile file("polishedmap-test-palette-map-all-undefined-status.asm");

	int status = run_writing_all_undefined_map_in_child(file.path());

	CHECK(status == CHILD_SUCCESS);
}

TEST_CASE("writing a palette map with every tile undefined leaves the file empty") {
	TileSettingsScope settings(true, false);
	TemporaryPaletteMapFile file("polishedmap-test-palette-map-all-undefined-empty.asm");

	run_writing_all_undefined_map_in_child(file.path());

	REQUIRE(std::filesystem::exists(file.path()));
	std::string contents = read_whole_file(file.path());
	CHECK(contents.empty());
}

TEST_CASE("writing a palette map with one defined tile writes that tile and trims the rest") {
	TileSettingsScope settings(true, false);
	TemporaryPaletteMapFile file("polishedmap-test-palette-map-one-tile.asm");
	Palette_Map palette_map;
	palette_map.palette(0, Palette::GRAY);

	bool written = palette_map.write_palette_map(file.path().c_str());

	CHECK(written);
	std::string contents = read_whole_file(file.path());
	CHECK(contents == EXPECTED_ONE_TILE_FILE);
}
