#include <filesystem>
#include <string>

#include "doctest.h"

#include "config.h"
#include "image.h"
#include "tileset.h"

static const size_t FIXTURE_TILES = 128;
static const size_t FIXTURE_TILES_PER_ROW = 16;
static const size_t FIXTURE_ROWS = FIXTURE_TILES / FIXTURE_TILES_PER_ROW;
static const size_t FIXTURE_WIDTH = FIXTURE_TILES_PER_ROW * TILE_SIZE;
static const size_t FIXTURE_HEIGHT = FIXTURE_ROWS * TILE_SIZE;
static const int RGB_DEPTH = 3;
static const int GRAY_LEVEL_STEP = 0x55;
static const int GRAY_LEVEL_COUNT = 4;
static const int TILE_PHASE_FACTOR = 7;
static const int ROW_PHASE_FACTOR = 3;
static const int TILE_GROUP_SHIFT = 2;
static const size_t OFFSET_TILES = 64;
static const size_t ALL_TILE_SLOTS = 256;
static const char *const NO_PALETTE_MAP_FILE = "polishedmap-test-prism-tileset-no-such-palette-map.asm";

class TilesetSettingsScope {
	bool previous_prism;
	bool previous_monochrome;
	bool previous_allow_256_tiles;
public:
	TilesetSettingsScope(bool prism, bool monochrome, bool allow_256_tiles) :
		previous_prism(Config::prism()), previous_monochrome(Config::monochrome()),
		previous_allow_256_tiles(Config::allow_256_tiles()) {
		Config::prism(prism);
		Config::monochrome(monochrome);
		Config::allow_256_tiles(allow_256_tiles);
	}
	~TilesetSettingsScope() {
		Config::prism(previous_prism);
		Config::monochrome(previous_monochrome);
		Config::allow_256_tiles(previous_allow_256_tiles);
	}
};

class TemporaryPngFile {
	std::filesystem::path file_path;
public:
	explicit TemporaryPngFile(const char *name) : file_path(std::filesystem::temp_directory_path() / name) {
		std::filesystem::remove(file_path);
	}
	~TemporaryPngFile() { std::filesystem::remove(file_path); }
	std::string path() const { return file_path.string(); }
	bool exists() const { return std::filesystem::exists(file_path); }
};

static uchar gray_pixel_of_fixture_tile(size_t tile, size_t x, size_t y) {
	size_t phase = tile * TILE_PHASE_FACTOR + x + ROW_PHASE_FACTOR * y + (tile >> TILE_GROUP_SHIFT);
	return (uchar)((phase % GRAY_LEVEL_COUNT) * GRAY_LEVEL_STEP);
}

static void fill_fixture_pixels(uchar *pixels) {
	for (size_t py = 0; py < FIXTURE_HEIGHT; py++) {
		for (size_t px = 0; px < FIXTURE_WIDTH; px++) {
			size_t tile = (py / TILE_SIZE) * FIXTURE_TILES_PER_ROW + px / TILE_SIZE;
			uchar gray = gray_pixel_of_fixture_tile(tile, px % TILE_SIZE, py % TILE_SIZE);
			uchar *pixel = pixels + (py * FIXTURE_WIDTH + px) * RGB_DEPTH;
			pixel[0] = gray;
			pixel[1] = gray;
			pixel[2] = gray;
		}
	}
}

static void write_fixture_png(const std::string &path) {
	uchar *pixels = new uchar[FIXTURE_WIDTH * FIXTURE_HEIGHT * RGB_DEPTH]();
	fill_fixture_pixels(pixels);
	Fl_RGB_Image *image = new Fl_RGB_Image(pixels, (int)FIXTURE_WIDTH, (int)FIXTURE_HEIGHT, RGB_DEPTH);
	image->alloc_array = 1;
	Image::Result result = Image::write_rgb_image(path.c_str(), image);
	delete image;
	REQUIRE(result == Image::Result::IMAGE_OK);
}

static void load_fixture_tileset(Tileset &tileset, const std::string &fixture_path) {
	tileset.read_palette_map(NO_PALETTE_MAP_FILE);
	Tileset::Result result = tileset.read_graphics(fixture_path.c_str(), NULL, NULL, Palettes::DAY);
	REQUIRE(result == Tileset::Result::GFX_OK);
	REQUIRE(tileset.num_tiles() == FIXTURE_TILES);
}

static void read_back_tileset(Tileset &tileset, const std::string &path) {
	Tileset::Result result = tileset.read_graphics(path.c_str(), NULL, NULL, Palettes::DAY);
	REQUIRE(result == Tileset::Result::GFX_OK);
}

static bool tiles_have_same_hues(const Tile *expected, const Tile *actual) {
	for (int y = 0; y < TILE_SIZE; y++) {
		for (int x = 0; x < TILE_SIZE; x++) {
			if (expected->hue(x, y) != actual->hue(x, y)) { return false; }
		}
	}
	return true;
}

static size_t first_tile_with_different_hues(const Tileset &expected, size_t expected_offset,
	const Tileset &actual, size_t count) {
	for (size_t k = 0; k < count; k++) {
		const Tile *expected_tile = expected.const_tile((uint8_t)(expected_offset + k));
		const Tile *actual_tile = actual.const_tile((uint8_t)k);
		if (!tiles_have_same_hues(expected_tile, actual_tile)) { return k; }
	}
	return count;
}

TEST_CASE("writing the tileset of a Prism project succeeds" * doctest::should_fail()) {
	TilesetSettingsScope settings(true, false, true);
	TemporaryPngFile fixture("polishedmap-test-prism-write-success-fixture.png");
	TemporaryPngFile out("polishedmap-test-prism-write-success-out.png");
	write_fixture_png(fixture.path());
	Tileset tileset;
	load_fixture_tileset(tileset, fixture.path());

	const char *failed_path = tileset.write_graphics(out.path().c_str(), "", "");

	CHECK(failed_path == nullptr);
}

TEST_CASE("writing the tileset of a Prism project with 256 tiles off keeps tiles $60 to $7F"
	* doctest::should_fail()) {
	TilesetSettingsScope settings(true, false, false);
	TemporaryPngFile fixture("polishedmap-test-prism-write-256-off-fixture.png");
	TemporaryPngFile out("polishedmap-test-prism-write-256-off-out.png");
	write_fixture_png(fixture.path());
	Tileset tileset;
	load_fixture_tileset(tileset, fixture.path());

	const char *failed_path = tileset.write_graphics(out.path().c_str(), "", "");

	CHECK(failed_path == nullptr);
	Tileset second;
	read_back_tileset(second, out.path());
	CHECK(second.num_tiles() == FIXTURE_TILES);
	size_t different_tile = first_tile_with_different_hues(tileset, 0, second, FIXTURE_TILES);
	CHECK(different_tile == FIXTURE_TILES);
}

TEST_CASE("writing the tileset of a Prism project from an offset writes the tiles after it"
	* doctest::should_fail()) {
	TilesetSettingsScope settings(true, false, true);
	TemporaryPngFile fixture("polishedmap-test-prism-write-offset-fixture.png");
	TemporaryPngFile out("polishedmap-test-prism-write-offset-out.png");
	write_fixture_png(fixture.path());
	Tileset tileset;
	load_fixture_tileset(tileset, fixture.path());

	Image::Result result = Image::write_tileset_image(out.path().c_str(), tileset, OFFSET_TILES);

	CHECK(result == Image::Result::IMAGE_OK);
	Tileset second;
	read_back_tileset(second, out.path());
	CHECK(second.num_tiles() == FIXTURE_TILES - OFFSET_TILES);
	size_t different_tile = first_tile_with_different_hues(tileset, OFFSET_TILES, second, FIXTURE_TILES - OFFSET_TILES);
	CHECK(different_tile == FIXTURE_TILES - OFFSET_TILES);
}

TEST_CASE("writing the tileset of a Prism project with nothing loaded writes no image") {
	TilesetSettingsScope settings(true, false, true);
	TemporaryPngFile out("polishedmap-test-prism-write-empty-out.png");
	Tileset tileset;

	Image::Result result = Image::write_tileset_image(out.path().c_str(), tileset);

	CHECK(result == Image::Result::IMAGE_EMPTY);
	CHECK_FALSE(out.exists());
}

TEST_CASE("writing a monochrome tileset writes every tile its palette map covers") {
	TilesetSettingsScope settings(false, true, true);
	TemporaryPngFile fixture("polishedmap-test-monochrome-write-fixture.png");
	TemporaryPngFile out("polishedmap-test-monochrome-write-out.png");
	write_fixture_png(fixture.path());
	Tileset tileset;
	load_fixture_tileset(tileset, fixture.path());

	const char *failed_path = tileset.write_graphics(out.path().c_str(), "", "");

	CHECK(failed_path == nullptr);
	Tileset second;
	read_back_tileset(second, out.path());
	CHECK(second.num_tiles() == ALL_TILE_SLOTS);
}
