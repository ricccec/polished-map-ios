#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "doctest.h"

#include "map.h"
#include "map-buttons.h"

static const uint8_t MAP_WIDTH = 3;
static const uint8_t MAP_HEIGHT = 2;
static const size_t MAP_SIZE = (size_t)MAP_WIDTH * MAP_HEIGHT;
static const std::vector<int> BLOCK_IDS = {0, 7, 255, 16, 128, 42};
static const int EXTRA_BLOCK_ID = 99;
static const int OVERFLOWING_BLOCK_ID = 256;

class TemporaryAsmMap {
	std::filesystem::path file_path;
public:
	TemporaryAsmMap(const char *name, const std::vector<int> &ids)
		: file_path(std::filesystem::temp_directory_path() / name) {
		std::ofstream stream(file_path, std::ios::binary);
		stream << "\tdb ";
		for (size_t i = 0; i < ids.size(); i++) {
			stream << (i ? ", " : "") << ids[i];
		}
		stream << "\n";
	}
	~TemporaryAsmMap() { std::filesystem::remove(file_path); }
	std::string path() const { return file_path.string(); }
};

struct Map_Of_Fixed_Size {
	Map map;

	Map_Of_Fixed_Size() : map() { map.size(MAP_WIDTH, MAP_HEIGHT); }

	~Map_Of_Fixed_Size() {
		for (size_t i = 0; i < map.size(); i++) { delete map.block(i); }
	}

	void check_block_matches_id(size_t i, int id) {
		INFO("block " << i);
		Block *block = map.block(i);
		REQUIRE(block != NULL);
		CHECK(block->id() == id);
		CHECK(block->row() == i / MAP_WIDTH);
		CHECK(block->col() == i % MAP_WIDTH);
	}
};

TEST_CASE("reading an asm map with as many values as blocks fills every block and succeeds") {
	Map_Of_Fixed_Size fixture;
	TemporaryAsmMap file("polishedmap-asm-exact.map", BLOCK_IDS);
	Map::Result result = fixture.map.read_blocks(file.path().c_str());
	CHECK(result == Map::Result::MAP_OK);
	CHECK(fixture.map.result() == Map::Result::MAP_OK);
	for (size_t i = 0; i < MAP_SIZE; i++) { fixture.check_block_matches_id(i, BLOCK_IDS[i]); }
	CHECK_FALSE(fixture.map.other_modified(file.path().c_str()));
}

TEST_CASE("reading an asm map one value short reports too short and sets no block") {
	Map_Of_Fixed_Size fixture;
	std::vector<int> ids(BLOCK_IDS.begin(), BLOCK_IDS.end() - 1);
	TemporaryAsmMap file("polishedmap-asm-short.map", ids);
	Map::Result result = fixture.map.read_blocks(file.path().c_str());
	CHECK(result == Map::Result::MAP_TOO_SHORT);
	CHECK(fixture.map.result() == Map::Result::MAP_TOO_SHORT);
	CHECK(fixture.map.block(0) == NULL);
}

TEST_CASE("reading an asm map one value long reports too long and sets the blocks") {
	Map_Of_Fixed_Size fixture;
	std::vector<int> ids = BLOCK_IDS;
	ids.push_back(EXTRA_BLOCK_ID);
	TemporaryAsmMap file("polishedmap-asm-long.map", ids);
	Map::Result result = fixture.map.read_blocks(file.path().c_str());
	CHECK(result == Map::Result::MAP_TOO_LONG);
	CHECK(fixture.map.result() == Map::Result::MAP_TOO_LONG);
	for (size_t i = 0; i < MAP_SIZE; i++) { fixture.check_block_matches_id(i, BLOCK_IDS[i]); }
	CHECK_FALSE(fixture.map.other_modified(file.path().c_str()));
}

TEST_CASE("reading an asm map from a missing path reports a bad file") {
	Map_Of_Fixed_Size fixture;
	std::string missing = (std::filesystem::temp_directory_path() / "polishedmap-asm-missing.map").string();
	Map::Result result = fixture.map.read_blocks(missing.c_str());
	CHECK(result == Map::Result::MAP_BAD_FILE);
	CHECK(fixture.map.result() == Map::Result::MAP_BAD_FILE);
	CHECK(fixture.map.block(0) == NULL);
}

TEST_CASE("reading an asm map with a value that overflows a byte reports a bad file") {
	Map_Of_Fixed_Size fixture;
	std::vector<int> ids = BLOCK_IDS;
	ids[1] = OVERFLOWING_BLOCK_ID;
	TemporaryAsmMap file("polishedmap-asm-overflow.map", ids);
	Map::Result result = fixture.map.read_blocks(file.path().c_str());
	CHECK(result == Map::Result::MAP_BAD_FILE);
	CHECK(fixture.map.result() == Map::Result::MAP_BAD_FILE);
	CHECK(fixture.map.block(0) == NULL);
}
