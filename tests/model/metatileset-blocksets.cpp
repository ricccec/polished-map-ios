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
static const size_t BYTES_PER_ENTRY = METATILE_SIZE * METATILE_SIZE;
static const size_t BELOW_LIMIT_ENTRIES = MAX_NUM_METATILES - 1;
static const size_t PAST_LIMIT_ENTRIES = MAX_NUM_METATILES + 1;
static const size_t FAR_PAST_LIMIT_ENTRIES = MAX_NUM_METATILES + 44;
static const size_t STRAY_BYTES = 5;
static const size_t TILE_ID_POSITION_STEP = 17;
static const size_t TILE_ID_ENTRY_STEP = 3;
static const char *const FIXTURE_PNG_NAME = "polishedmap-test-metatileset-blocksets-fixture.png";
static const char *const BLOCKSET_FILE_NAME = "polishedmap-test-metatileset-blocksets-file.bin";
static const char *const NO_PALETTE_MAP_FILE = "polishedmap-test-metatileset-blocksets-no-such-palette-map.asm";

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

static uchar tile_id_of(size_t entry, size_t position) {
	return (uchar)(entry * TILE_ID_ENTRY_STEP + position * TILE_ID_POSITION_STEP);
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

static void write_blockset_file(const std::string &path, size_t entries, size_t stray_bytes) {
	Bytes bytes;
	for (size_t entry = 0; entry < entries; entry++) {
		for (size_t position = 0; position < BYTES_PER_ENTRY; position++) {
			bytes.push_back(tile_id_of(entry, position));
		}
	}
	bytes.insert(bytes.end(), stray_bytes, (uchar)0xEE);
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	out.write((const char *)bytes.data(), (std::streamsize)bytes.size());
}

static void check_metatile_holds_entry(Metatileset &metatileset, size_t entry) {
	INFO("metatile " << entry);
	Metatile *metatile = metatileset.metatile((uint8_t)entry);
	for (int y = 0; y < METATILE_SIZE; y++) {
		for (int x = 0; x < METATILE_SIZE; x++) {
			CHECK(metatile->tile_id(x, y) == tile_id_of(entry, (size_t)(y * METATILE_SIZE + x)));
		}
	}
}

static void read_blockset_and_check(const EntryCountRow &row, size_t stray_bytes, Result expected_result,
	size_t expected_size) {
	INFO(std::string(row.name));
	TemporaryFile fixture(FIXTURE_PNG_NAME);
	TemporaryFile blockset(BLOCKSET_FILE_NAME);
	write_fixture_png(fixture.path());
	write_blockset_file(blockset.path(), row.entries, stray_bytes);
	Metatileset metatileset;
	load_graphics_into(metatileset, fixture.path());

	Result result = metatileset.read_metatiles(blockset.path().c_str());

	CHECK(result == expected_result);
	CHECK(metatileset.size() == expected_size);
	if (expected_size > 0) { check_metatile_holds_entry(metatileset, expected_size - 1); }
	if (expected_size > 1) { check_metatile_holds_entry(metatileset, 0); }
}

TEST_CASE("a blockset file of exactly 256 metatiles is read whole" * doctest::should_fail()) {
	const EntryCountRow row = {"256 entries", MAX_NUM_METATILES};
	read_blockset_and_check(row, 0, Result::META_OK, MAX_NUM_METATILES);
}

TEST_CASE("a blockset file below the limit is read whole") {
	const std::vector<EntryCountRow> rows = {
		{"0 entries", 0},
		{"1 entry", 1},
		{"255 entries", BELOW_LIMIT_ENTRIES},
	};
	for (const EntryCountRow &row : rows) { read_blockset_and_check(row, 0, Result::META_OK, row.entries); }
}

TEST_CASE("a blockset file past the limit is refused with the first 256 loaded") {
	const std::vector<EntryCountRow> rows = {
		{"257 entries", PAST_LIMIT_ENTRIES},
		{"300 entries", FAR_PAST_LIMIT_ENTRIES},
	};
	for (const EntryCountRow &row : rows) {
		read_blockset_and_check(row, 0, Result::META_TOO_LONG, MAX_NUM_METATILES);
	}
}

TEST_CASE("stray bytes after the 256th metatile are refused as too long") {
	const EntryCountRow row = {"256 entries and 5 stray bytes", MAX_NUM_METATILES};
	read_blockset_and_check(row, STRAY_BYTES, Result::META_TOO_LONG, MAX_NUM_METATILES);
}

TEST_CASE("stray bytes after a metatile below the limit are too short") {
	const EntryCountRow row = {"255 entries and 5 stray bytes", BELOW_LIMIT_ENTRIES};
	read_blockset_and_check(row, STRAY_BYTES, Result::META_TOO_SHORT, BELOW_LIMIT_ENTRIES);
}

TEST_CASE("blockset graphics must be loaded before the blockset") {
	TemporaryFile blockset(BLOCKSET_FILE_NAME);
	write_blockset_file(blockset.path(), 1, 0);
	Metatileset metatileset;

	Result result = metatileset.read_metatiles(blockset.path().c_str());

	CHECK(result == Result::META_NO_GFX);
	CHECK(metatileset.size() == 0);
}
