#include <sstream>
#include <string>

#include "doctest.h"

#include "map-constants.h"

struct Size_Read {
	bool accepted;
	int width, height;
};

static const int UNREAD_WIDTH = 77;
static const int UNREAD_HEIGHT = 66;
static const int FIRST_NUMBER = 10;
static const int SECOND_NUMBER = 9;
static const int MIN_SIDE = 1;
static const int MAX_SIDE = 255;
static const int BELOW_MIN_SIDE = MIN_SIDE - 1;
static const int ABOVE_MAX_SIDE = MAX_SIDE + 1;
static const Map_Size_Field_Order WIDTH_FIRST = Map_Size_Field_Order::WIDTH_FIRST;
static const Map_Size_Field_Order HEIGHT_FIRST = Map_Size_Field_Order::HEIGHT_FIRST;

static Size_Read read_size_from(const char *text, Map_Size_Field_Order order) {
	std::istringstream fields(text);
	Size_Read read = {false, UNREAD_WIDTH, UNREAD_HEIGHT};
	read.accepted = read_map_constant_size(fields, order, read.width, read.height);
	return read;
}

static void check_text_is_not_a_size(const char *text, Map_Size_Field_Order order) {
	INFO("text: \"" << std::string(text) << "\"");
	const Size_Read read = read_size_from(text, order);
	CHECK_FALSE(read.accepted);
}

TEST_CASE("a size line with the height missing is not a size" * doctest::should_fail()) {
	check_text_is_not_a_size(" 3", WIDTH_FIRST);
}

TEST_CASE("a size line with the width missing is not a size" * doctest::should_fail()) {
	check_text_is_not_a_size(" 3", HEIGHT_FIRST);
}

TEST_CASE("a size line with no numbers is not a size" * doctest::should_fail()) {
	check_text_is_not_a_size("", WIDTH_FIRST);
	check_text_is_not_a_size("", HEIGHT_FIRST);
}

TEST_CASE("a size line with two numbers and no separator is not a size" * doctest::should_fail()) {
	check_text_is_not_a_size(" 3 4", WIDTH_FIRST);
}

TEST_CASE("a size line reads width then height for a width-first macro") {
	const Size_Read read = read_size_from(" 10, 9", WIDTH_FIRST);
	CHECK(read.accepted);
	CHECK_EQ(read.width, FIRST_NUMBER);
	CHECK_EQ(read.height, SECOND_NUMBER);
}

TEST_CASE("a size line reads height then width for a height-first macro") {
	const Size_Read read = read_size_from(" 9, 10", HEIGHT_FIRST);
	CHECK(read.accepted);
	CHECK_EQ(read.width, FIRST_NUMBER);
	CHECK_EQ(read.height, SECOND_NUMBER);
}

TEST_CASE("a size line followed by a comment is read") {
	const Size_Read read = read_size_from(" 10, 9 ; $12", WIDTH_FIRST);
	CHECK(read.accepted);
	CHECK_EQ(read.width, FIRST_NUMBER);
	CHECK_EQ(read.height, SECOND_NUMBER);
}

TEST_CASE("a size line with a field that is not a number is not a size") {
	check_text_is_not_a_size(" x, 4", WIDTH_FIRST);
	check_text_is_not_a_size(" 3, x", WIDTH_FIRST);
	check_text_is_not_a_size(" x, 4", HEIGHT_FIRST);
	check_text_is_not_a_size(" 3, x", HEIGHT_FIRST);
}

TEST_CASE("sizes outside 1 to 255 are not valid") {
	CHECK_FALSE(is_valid_map_size(BELOW_MIN_SIDE, SECOND_NUMBER));
	CHECK_FALSE(is_valid_map_size(ABOVE_MAX_SIDE, SECOND_NUMBER));
	CHECK_FALSE(is_valid_map_size(FIRST_NUMBER, BELOW_MIN_SIDE));
	CHECK_FALSE(is_valid_map_size(FIRST_NUMBER, ABOVE_MAX_SIDE));
	CHECK(is_valid_map_size(MIN_SIDE, SECOND_NUMBER));
	CHECK(is_valid_map_size(MAX_SIDE, SECOND_NUMBER));
	CHECK(is_valid_map_size(FIRST_NUMBER, MIN_SIDE));
	CHECK(is_valid_map_size(FIRST_NUMBER, MAX_SIDE));
}

TEST_CASE("a size line outside 1 to 255 is not a size") {
	check_text_is_not_a_size(" 0, 9", WIDTH_FIRST);
	check_text_is_not_a_size(" 256, 9", WIDTH_FIRST);
	check_text_is_not_a_size(" 10, 0", WIDTH_FIRST);
	check_text_is_not_a_size(" 10, 256", WIDTH_FIRST);
}
