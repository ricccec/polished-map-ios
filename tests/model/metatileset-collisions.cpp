#include <sanitizer/common_interface_defs.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "doctest.h"

#include "image.h"
#include "metatileset.h"
#include "tileset.h"

using Result = Metatileset::Result;
using Bytes = std::vector<uchar>;

static const size_t FIXTURE_TILES = 128;
static const size_t FIXTURE_TILES_PER_ROW = 16;
static const size_t FIXTURE_ROWS = FIXTURE_TILES / FIXTURE_TILES_PER_ROW;
static const size_t FIXTURE_WIDTH = FIXTURE_TILES_PER_ROW * TILE_SIZE;
static const size_t FIXTURE_HEIGHT = FIXTURE_ROWS * TILE_SIZE;
static const int RGB_DEPTH = 3;
static const int GRAY_LEVEL_STEP = 0x55;
static const int GRAY_LEVEL_COUNT = 4;
static const int EXIT_CODE_RESULT_OFFSET = 10;
static const int EXIT_CODE_CHANGED_METATILE_STEP = 10;
static const size_t ONE_ENTRY = 1;
static const size_t OVER_FULL_BLOCKSET_ENTRIES = MAX_NUM_METATILES + 1;
static const size_t SMALL_BLOCKSET_SIZE = 3;
static const size_t ONE_PAST_SMALL_BLOCKSET = SMALL_BLOCKSET_SIZE + 1;
static const size_t SHORT_FILE_ENTRIES = 2;
static const size_t PARTIAL_ENTRY_BYTES = NUM_QUADRANTS + 1;
static const uchar EMPTY_BIN_COLLISION = 0;
static const uchar BIN_COLLISION_BASE = 0x11;
static const uchar BIN_COLLISION_ENTRY_STEP = 0x10;
static const char *const EMPTY_ASM_COLLISION = "";
static const char *const FIXTURE_PNG_NAME = "polishedmap-test-metatileset-collisions-fixture.png";
static const char *const COLLISIONS_FILE_NAME = "polishedmap-test-metatileset-collisions-file";
static const char *const NO_PALETTE_MAP_FILE = "polishedmap-test-metatileset-collisions-no-such-palette-map.asm";
static const char *const SANITIZER_REPORT_NAME = "polishedmap-test-metatileset-collisions-report";

struct ChildOutcome {
	bool crashed;
	Result result;
	bool changed_a_metatile;
};

struct EntryCountRow {
	const char *name;
	size_t entries;
};

class TemporaryFile {
	std::filesystem::path file_path;
public:
	explicit TemporaryFile(const char *name) : file_path(std::filesystem::temp_directory_path() / name) {
		std::filesystem::remove(file_path);
	}
	~TemporaryFile() { std::filesystem::remove(file_path); }
	std::string path() const { return file_path.string(); }
};

static uchar bin_collision_of(size_t entry, size_t quadrant) {
	return (uchar)(BIN_COLLISION_BASE + BIN_COLLISION_ENTRY_STEP * entry + quadrant);
}

static std::string asm_collision_of(size_t entry, size_t quadrant) {
	return "COLL_" + std::to_string(entry) + "_" + std::to_string(quadrant);
}

static void write_fixture_png(const std::string &path) {
	uchar *pixels = new uchar[FIXTURE_WIDTH * FIXTURE_HEIGHT * RGB_DEPTH]();
	for (size_t k = 0; k < FIXTURE_WIDTH * FIXTURE_HEIGHT * RGB_DEPTH; k++) {
		pixels[k] = (uchar)(((k / RGB_DEPTH) % GRAY_LEVEL_COUNT) * GRAY_LEVEL_STEP);
	}
	Fl_RGB_Image *image = new Fl_RGB_Image(pixels, (int)FIXTURE_WIDTH, (int)FIXTURE_HEIGHT, RGB_DEPTH);
	image->alloc_array = 1;
	Image::Result result = Image::write_rgb_image(path.c_str(), image);
	delete image;
	REQUIRE(result == Image::Result::IMAGE_OK);
}

static void load_graphics_into(Metatileset &metatileset, const std::string &fixture_path) {
	metatileset.tileset().read_palette_map(NO_PALETTE_MAP_FILE);
	Tileset::Result result = metatileset.tileset().read_graphics(fixture_path.c_str(), NULL, NULL, Palettes::DAY);
	REQUIRE(result == Tileset::Result::GFX_OK);
	REQUIRE(metatileset.tileset().num_tiles() == FIXTURE_TILES);
}

static void write_bin_collisions_file(const std::string &path, size_t entries) {
	Bytes bytes;
	for (size_t entry = 0; entry < entries; entry++) {
		for (size_t q = 0; q < NUM_QUADRANTS; q++) { bytes.push_back(bin_collision_of(entry, q)); }
	}
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	out.write((const char *)bytes.data(), (std::streamsize)bytes.size());
}

static void write_partial_bin_collisions_file(const std::string &path, size_t bytes_count) {
	Bytes bytes(bytes_count, BIN_COLLISION_BASE);
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	out.write((const char *)bytes.data(), (std::streamsize)bytes.size());
}

static void write_asm_collisions_file(const std::string &path, size_t entries) {
	std::ofstream out(path, std::ios::trunc);
	for (size_t entry = 0; entry < entries; entry++) {
		out << "\ttilecoll " << asm_collision_of(entry, 0) << ", " << asm_collision_of(entry, 1) << ", "
			<< asm_collision_of(entry, 2) << ", " << asm_collision_of(entry, 3) << " ; entry\n";
	}
}

static bool metatile_is_untouched(Metatileset &metatileset, size_t id) {
	Metatile *metatile = metatileset.metatile((uint8_t)id);
	for (int q = 0; q < NUM_QUADRANTS; q++) {
		if (metatile->bin_collision((Quadrant)q) != EMPTY_BIN_COLLISION) { return false; }
		if (metatile->collision((Quadrant)q) != EMPTY_ASM_COLLISION) { return false; }
	}
	return true;
}

static bool any_metatile_changed(Metatileset &metatileset) {
	for (size_t id = 0; id < MAX_NUM_METATILES; id++) {
		if (!metatile_is_untouched(metatileset, id)) { return true; }
	}
	return false;
}

static void remove_sanitizer_reports() {
	std::filesystem::path folder = std::filesystem::temp_directory_path();
	for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(folder)) {
		std::string name = entry.path().filename().string();
		if (name.rfind(SANITIZER_REPORT_NAME, 0) == 0) { std::filesystem::remove(entry.path()); }
	}
}

static ChildOutcome read_collisions_into_empty_blockset_in_child(bool binary, size_t entries) {
	TemporaryFile fixture(FIXTURE_PNG_NAME);
	TemporaryFile collisions(COLLISIONS_FILE_NAME);
	write_fixture_png(fixture.path());
	if (binary) { write_bin_collisions_file(collisions.path(), entries); }
	else { write_asm_collisions_file(collisions.path(), entries); }
	std::string report_path = (std::filesystem::temp_directory_path() / SANITIZER_REPORT_NAME).string();
	fflush(stdout);
	fflush(stderr);
	pid_t child = fork();
	if (child == 0) {
		signal(SIGABRT, SIG_DFL);
		signal(SIGSEGV, SIG_DFL);
		__sanitizer_set_report_path(report_path.c_str());
		Metatileset metatileset;
		load_graphics_into(metatileset, fixture.path());
		metatileset.bin_collisions(binary);
		Result result = metatileset.read_collisions(collisions.path().c_str());
		bool changed = metatileset.size() != 0 || any_metatile_changed(metatileset);
		_exit(EXIT_CODE_RESULT_OFFSET + (int)result + (changed ? EXIT_CODE_CHANGED_METATILE_STEP : 0));
	}
	int status = 0;
	waitpid(child, &status, 0);
	remove_sanitizer_reports();
	ChildOutcome outcome{true, Result::META_NULL, false};
	if (WIFEXITED(status)) {
		int code = WEXITSTATUS(status) - EXIT_CODE_RESULT_OFFSET;
		outcome.crashed = false;
		outcome.changed_a_metatile = code >= EXIT_CODE_CHANGED_METATILE_STEP;
		outcome.result = (Result)(code % EXIT_CODE_CHANGED_METATILE_STEP);
	}
	return outcome;
}

static void check_every_row_reads_nothing_into_empty_blockset(bool binary, const std::vector<EntryCountRow> &rows) {
	for (const EntryCountRow &row : rows) {
		INFO(std::string(row.name));
		ChildOutcome outcome = read_collisions_into_empty_blockset_in_child(binary, row.entries);
		CHECK_FALSE(outcome.crashed);
		CHECK(outcome.result == Result::META_OK);
		CHECK_FALSE(outcome.changed_a_metatile);
	}
}

class BlocksetWithGraphics {
	TemporaryFile fixture;
public:
	Metatileset metatileset;
	explicit BlocksetWithGraphics(size_t metatile_count) : fixture(FIXTURE_PNG_NAME) {
		write_fixture_png(fixture.path());
		load_graphics_into(metatileset, fixture.path());
		metatileset.size(metatile_count);
	}
};

static void check_metatile_has_entry_collisions(Metatileset &metatileset, size_t entry, bool binary) {
	INFO("metatile " << entry);
	Metatile *metatile = metatileset.metatile((uint8_t)entry);
	for (size_t q = 0; q < NUM_QUADRANTS; q++) {
		if (binary) { CHECK(metatile->bin_collision((Quadrant)q) == bin_collision_of(entry, q)); }
		else { CHECK(metatile->collision((Quadrant)q) == asm_collision_of(entry, q)); }
	}
}

TEST_CASE("a binary collisions file read into an empty blockset reads nothing" * doctest::should_fail()) {
	const std::vector<EntryCountRow> rows = {
		{"1 entry", ONE_ENTRY},
		{"256 entries", MAX_NUM_METATILES},
		{"257 entries", OVER_FULL_BLOCKSET_ENTRIES},
	};
	check_every_row_reads_nothing_into_empty_blockset(true, rows);
}

TEST_CASE("an asm collisions file read into an empty blockset reads nothing" * doctest::should_fail()) {
	const std::vector<EntryCountRow> rows = {
		{"1 line", ONE_ENTRY},
		{"256 lines", MAX_NUM_METATILES},
		{"257 lines", OVER_FULL_BLOCKSET_ENTRIES},
	};
	check_every_row_reads_nothing_into_empty_blockset(false, rows);
}

TEST_CASE("a binary collisions file reads one entry per metatile of the blockset") {
	BlocksetWithGraphics blockset(SMALL_BLOCKSET_SIZE);
	TemporaryFile collisions(COLLISIONS_FILE_NAME);
	write_bin_collisions_file(collisions.path(), ONE_PAST_SMALL_BLOCKSET);
	blockset.metatileset.bin_collisions(true);

	Result result = blockset.metatileset.read_collisions(collisions.path().c_str());

	CHECK(result == Result::META_OK);
	for (size_t entry = 0; entry < SMALL_BLOCKSET_SIZE; entry++) {
		check_metatile_has_entry_collisions(blockset.metatileset, entry, true);
	}
	CHECK(metatile_is_untouched(blockset.metatileset, SMALL_BLOCKSET_SIZE));
}

TEST_CASE("an asm collisions file reads one entry per metatile of the blockset") {
	BlocksetWithGraphics blockset(SMALL_BLOCKSET_SIZE);
	TemporaryFile collisions(COLLISIONS_FILE_NAME);
	write_asm_collisions_file(collisions.path(), ONE_PAST_SMALL_BLOCKSET);
	blockset.metatileset.bin_collisions(false);

	Result result = blockset.metatileset.read_collisions(collisions.path().c_str());

	CHECK(result == Result::META_OK);
	for (size_t entry = 0; entry < SMALL_BLOCKSET_SIZE; entry++) {
		check_metatile_has_entry_collisions(blockset.metatileset, entry, false);
	}
	CHECK(metatile_is_untouched(blockset.metatileset, SMALL_BLOCKSET_SIZE));
}

TEST_CASE("a binary collisions file shorter than the blockset leaves the other metatiles unchanged") {
	BlocksetWithGraphics blockset(SMALL_BLOCKSET_SIZE);
	TemporaryFile collisions(COLLISIONS_FILE_NAME);
	write_bin_collisions_file(collisions.path(), SHORT_FILE_ENTRIES);
	blockset.metatileset.bin_collisions(true);

	Result result = blockset.metatileset.read_collisions(collisions.path().c_str());

	CHECK(result == Result::META_OK);
	for (size_t entry = 0; entry < SHORT_FILE_ENTRIES; entry++) {
		check_metatile_has_entry_collisions(blockset.metatileset, entry, true);
	}
	CHECK(metatile_is_untouched(blockset.metatileset, SHORT_FILE_ENTRIES));
}

TEST_CASE("a binary collisions file ending in a partial entry is too short") {
	BlocksetWithGraphics blockset(SMALL_BLOCKSET_SIZE);
	TemporaryFile collisions(COLLISIONS_FILE_NAME);
	write_partial_bin_collisions_file(collisions.path(), PARTIAL_ENTRY_BYTES);
	blockset.metatileset.bin_collisions(true);

	Result result = blockset.metatileset.read_collisions(collisions.path().c_str());

	CHECK(result == Result::META_TOO_SHORT);
}

TEST_CASE("collisions read before graphics are loaded report no graphics") {
	const bool formats[] = {true, false};
	for (bool binary : formats) {
		INFO(std::string(binary ? "binary" : "asm"));
		TemporaryFile collisions(COLLISIONS_FILE_NAME);
		if (binary) { write_bin_collisions_file(collisions.path(), ONE_ENTRY); }
		else { write_asm_collisions_file(collisions.path(), ONE_ENTRY); }
		Metatileset metatileset;
		metatileset.size(SMALL_BLOCKSET_SIZE);
		metatileset.bin_collisions(binary);

		Result result = metatileset.read_collisions(collisions.path().c_str());

		CHECK(result == Result::META_NO_GFX);
	}
}
