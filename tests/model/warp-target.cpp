#include <sanitizer/common_interface_defs.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <FL/filename.H>

#include "doctest.h"

#include "map-events.h"

static const int EXIT_CODE_EMPTY_PATH = 10;
static const int EXIT_CODE_NON_EMPTY_PATH = 11;
static const size_t PATH_BUFFER_SIZE = FL_PATH_MAX;
static const size_t FAR_OVER_BUFFER_FACTOR = 4;
static const char FILL_CHARACTER = 'x';
static const char *const MAPS_DIRECTORY = "/maps/";
static const char *const BLK_EXTENSION = ".blk";
static const char *const OPEN_MAP_NAME = "Route1";
static const char *const OTHER_MAP_NAME = "Route2";
static const char *const SANITIZER_REPORT_NAME = "polishedmap-test-warp-target-report";

struct ChildOutcome {
	bool crashed;
	bool path_is_empty;
};

struct DestinationLengthRow {
	const char *name;
	size_t destination_length;
};

static std::string blk_file_in_maps_directory() {
	return std::string(MAPS_DIRECTORY) + OPEN_MAP_NAME + BLK_EXTENSION;
}

static std::string destination_with_target_path_of_length(size_t path_length) {
	size_t fixed_length = std::string(MAPS_DIRECTORY).size() + std::string(BLK_EXTENSION).size();
	return std::string(path_length - fixed_length, FILL_CHARACTER);
}

static void remove_sanitizer_reports() {
	std::filesystem::path folder = std::filesystem::temp_directory_path();
	for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(folder)) {
		std::string name = entry.path().filename().string();
		if (name.rfind(SANITIZER_REPORT_NAME, 0) == 0) { std::filesystem::remove(entry.path()); }
	}
}

static ChildOutcome build_warp_target_path_in_child(const std::string &blk_file, const std::string &destination) {
	std::string report_path = (std::filesystem::temp_directory_path() / SANITIZER_REPORT_NAME).string();
	fflush(stdout);
	fflush(stderr);
	pid_t child = fork();
	if (child == 0) {
		signal(SIGABRT, SIG_DFL);
		signal(SIGSEGV, SIG_DFL);
		__sanitizer_set_report_path(report_path.c_str());
		std::string path = warp_target_path(blk_file, destination);
		_exit(path.empty() ? EXIT_CODE_EMPTY_PATH : EXIT_CODE_NON_EMPTY_PATH);
	}
	int status = 0;
	waitpid(child, &status, 0);
	remove_sanitizer_reports();
	ChildOutcome outcome{true, false};
	if (WIFEXITED(status)) {
		outcome.crashed = false;
		outcome.path_is_empty = WEXITSTATUS(status) == EXIT_CODE_EMPTY_PATH;
	}
	return outcome;
}

static void check_every_destination_is_refused(const std::vector<DestinationLengthRow> &rows) {
	for (const DestinationLengthRow &row : rows) {
		INFO(std::string(row.name));
		std::string destination(row.destination_length, FILL_CHARACTER);
		ChildOutcome outcome = build_warp_target_path_in_child(blk_file_in_maps_directory(), destination);
		CHECK_FALSE(outcome.crashed);
		CHECK(outcome.path_is_empty);
	}
}

TEST_CASE("a warp destination longer than the path buffer is refused" * doctest::should_fail()) {
	size_t directory_length = std::string(MAPS_DIRECTORY).size();
	std::vector<DestinationLengthRow> rows = {
		{"first destination length that overruns the buffer", PATH_BUFFER_SIZE - directory_length},
		{"destination as long as the buffer", PATH_BUFFER_SIZE},
		{"destination far over the buffer", FAR_OVER_BUFFER_FACTOR * PATH_BUFFER_SIZE},
	};
	check_every_destination_is_refused(rows);
}

TEST_CASE("a warp path that fills the buffer exactly to its last byte is refused" * doctest::should_fail()) {
	std::string destination = destination_with_target_path_of_length(PATH_BUFFER_SIZE);
	REQUIRE(std::string(MAPS_DIRECTORY).size() + destination.size() + std::string(BLK_EXTENSION).size() == PATH_BUFFER_SIZE);
	std::vector<DestinationLengthRow> rows = {{"path of exactly the buffer size", destination.size()}};
	check_every_destination_is_refused(rows);
}

TEST_CASE("a warp destination replaces the file name and keeps the extension") {
	std::string with_directory = warp_target_path(blk_file_in_maps_directory(), OTHER_MAP_NAME);
	CHECK(with_directory == std::string(MAPS_DIRECTORY) + OTHER_MAP_NAME + BLK_EXTENSION);
	std::string without_directory = warp_target_path(std::string(OPEN_MAP_NAME) + BLK_EXTENSION, OTHER_MAP_NAME);
	CHECK(without_directory == std::string(OTHER_MAP_NAME) + BLK_EXTENSION);
}

TEST_CASE("a warp path of the longest allowed length is built") {
	std::string destination = destination_with_target_path_of_length(PATH_BUFFER_SIZE - 1);
	std::string path = warp_target_path(blk_file_in_maps_directory(), destination);
	CHECK(path == std::string(MAPS_DIRECTORY) + destination + BLK_EXTENSION);
	CHECK(path.size() == PATH_BUFFER_SIZE - 1);
}

TEST_CASE("a warp destination equal to the open map gives the open map's path") {
	std::string blk_file = blk_file_in_maps_directory();
	CHECK(warp_target_path(blk_file, OPEN_MAP_NAME) == blk_file);
}

TEST_CASE("a blk file with no extension keeps none") {
	std::string blk_file = std::string(MAPS_DIRECTORY) + OPEN_MAP_NAME;
	CHECK(warp_target_path(blk_file, OTHER_MAP_NAME) == std::string(MAPS_DIRECTORY) + OTHER_MAP_NAME);
}
