#include <vector>

#include "doctest.h"

#include "map.h"
#include "event.h"

static const uint8_t MAP_WIDTH = 4;
static const uint8_t MAP_HEIGHT = 3;
static const int16_t EVENTS_PER_BLOCK = 2;
static const int16_t LAST_EVENT_X = MAP_WIDTH * EVENTS_PER_BLOCK - 1;
static const int16_t LAST_EVENT_Y = MAP_HEIGHT * EVENTS_PER_BLOCK - 1;
static const int16_t ONE_PAST_LAST_EVENT_X = LAST_EVENT_X + 1;
static const int16_t ONE_PAST_LAST_EVENT_Y = LAST_EVENT_Y + 1;
static const int16_t JUST_OUTSIDE = -1;
static const int16_t FURTHER_OUTSIDE = -2;
static const int16_t EVENT_LINE = 1;
static const int WARP_ID = 0;
static const Event_Meta PLAIN_EVENT = {EventTexture::TX_RED, 'x', 0, false, false};

struct Coordinates {
	int16_t x, y;
};

struct Map_With_Block_Per_Cell {
	Map map;
	std::vector<Block *> blocks;

	Map_With_Block_Per_Cell() : map(), blocks() {
		map.size(MAP_WIDTH, MAP_HEIGHT);
		for (uint8_t row = 0; row < MAP_HEIGHT; row++) {
			for (uint8_t col = 0; col < MAP_WIDTH; col++) {
				Block *block = new Block(row, col, (uint8_t)(row * MAP_WIDTH + col));
				blocks.push_back(block);
				map.block(col, row, block);
			}
		}
	}

	~Map_With_Block_Per_Cell() {
		for (Block *block : blocks) { delete block; }
	}

	Block *block_at(uint8_t col, uint8_t row) const { return blocks[(size_t)row * MAP_WIDTH + col]; }

	Block *block_under_event(int16_t x, int16_t y) {
		Event *event = new Event(EVENT_LINE, "", "", PLAIN_EVENT, "", WARP_ID);
		event->coords(x, y);
		Block *found = map.block_under(event);
		delete event;
		return found;
	}

	void check_event_has_no_block(int16_t x, int16_t y) {
		INFO("event at (" << x << ", " << y << ")");
		Block *found = block_under_event(x, y);
		CHECK(found == NULL);
	}

	void check_event_finds_block(int16_t x, int16_t y, uint8_t col, uint8_t row) {
		INFO("event at (" << x << ", " << y << "), expected block (" << (int)col << ", " << (int)row << ")");
		Block *found = block_under_event(x, y);
		Block *expected = block_at(col, row);
		CHECK(found == expected);
	}
};

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "an event at x -1 has no block" * doctest::should_fail()) {
	check_event_has_no_block(JUST_OUTSIDE, 0);
	check_event_has_no_block(JUST_OUTSIDE, 1);
	check_event_has_no_block(JUST_OUTSIDE, LAST_EVENT_Y);
}

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "an event at y -1 has no block" * doctest::should_fail()) {
	check_event_has_no_block(0, JUST_OUTSIDE);
	check_event_has_no_block(1, JUST_OUTSIDE);
	check_event_has_no_block(LAST_EVENT_X, JUST_OUTSIDE);
}

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "an event at x -1 and y -1 has no block" * doctest::should_fail()) {
	check_event_has_no_block(JUST_OUTSIDE, JUST_OUTSIDE);
}

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "an event further out than -1 has no block") {
	const int16_t outside_coordinates[] = {FURTHER_OUTSIDE, -3, MIN_EVENT_COORD};
	for (int16_t outside : outside_coordinates) {
		check_event_has_no_block(outside, 0);
		check_event_has_no_block(0, outside);
	}
}

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "an event over the first block finds block (0, 0)") {
	check_event_finds_block(0, 0, 0, 0);
	check_event_finds_block(1, 1, 0, 0);
	check_event_finds_block(1, 0, 0, 0);
	check_event_finds_block(0, 1, 0, 0);
}

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "an event finds the block holding its coordinates") {
	const Coordinates events[] = {{2, 0}, {3, 1}, {5, 1}, {0, 2}, {7, 5}, {4, 3}};
	for (const Coordinates &event : events) {
		check_event_finds_block(event.x, event.y, (uint8_t)(event.x / EVENTS_PER_BLOCK), (uint8_t)(event.y / EVENTS_PER_BLOCK));
	}
}

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "an event over the last block finds it, and one past it has none") {
	check_event_finds_block(LAST_EVENT_X, LAST_EVENT_Y, MAP_WIDTH - 1, MAP_HEIGHT - 1);
	check_event_has_no_block(ONE_PAST_LAST_EVENT_X, 0);
	check_event_has_no_block(0, ONE_PAST_LAST_EVENT_Y);
	check_event_has_no_block(ONE_PAST_LAST_EVENT_X, ONE_PAST_LAST_EVENT_Y);
}

TEST_CASE_FIXTURE(Map_With_Block_Per_Cell, "no event has no block") {
	Block *found = map.block_under(NULL);
	CHECK(found == NULL);
}
