#include <cstring>
#include <string>

#include "doctest.h"

#include "ruler.h"

static const bool HEX = true;
static const bool DECIMAL = false;
static const size_t LABEL_BUFFER_SIZE = 8;
static const char NEWLINE = '\n';

struct Label_Row {
	int n;
	const char *expected;
};

static std::string tick_label(int n, bool hex) {
	char buffer[LABEL_BUFFER_SIZE];
	memset(buffer, 0, sizeof(buffer));
	print_tick_label(buffer, n, hex);
	return std::string(buffer);
}

static void check_label_is(int n, bool hex, const char *expected) {
	INFO("n: " << n << ", hex: " << hex);
	const std::string label = tick_label(n, hex);
	CHECK(label == std::string(expected));
}

static void check_label_has_no_newline(int n, bool hex) {
	INFO("n: " << n << ", hex: " << hex);
	const std::string label = tick_label(n, hex);
	CHECK(label.find(NEWLINE) == std::string::npos);
}

TEST_CASE("a negative hex tick label has no newline" * doctest::should_fail()) {
	check_label_is(-1, HEX, "-01");
	check_label_is(-2, HEX, "-02");
}

TEST_CASE("a negative hex tick label is the magnitude in two upper-case digits" * doctest::should_fail()) {
	const Label_Row rows[] = {{-10, "-0A"}, {-16, "-10"}, {-255, "-FF"}};
	for (const Label_Row &row : rows) {
		check_label_is(row.n, HEX, row.expected);
	}
}

TEST_CASE("a negative hex tick label contains nothing after its digits" * doctest::should_fail()) {
	const int values[] = {-1, -2, -16};
	for (int n : values) {
		INFO("n: " << n);
		const std::string label = tick_label(n, HEX);
		CHECK(label.length() == 3);
		check_label_has_no_newline(n, HEX);
	}
}

TEST_CASE("a non-negative hex tick label is two upper-case digits") {
	const Label_Row rows[] = {{0, "00"}, {1, "01"}, {9, "09"}, {10, "0A"}, {15, "0F"}, {255, "FF"}};
	for (const Label_Row &row : rows) {
		check_label_is(row.n, HEX, row.expected);
		check_label_has_no_newline(row.n, HEX);
	}
}

TEST_CASE("a decimal tick label is the number") {
	const Label_Row rows[] = {{0, "0"}, {7, "7"}, {10, "10"}, {-3, "-3"}, {-12, "-12"}};
	for (const Label_Row &row : rows) {
		check_label_is(row.n, DECIMAL, row.expected);
		check_label_has_no_newline(row.n, DECIMAL);
	}
}

TEST_CASE("the hex flag chooses the base") {
	check_label_is(10, HEX, "0A");
	check_label_is(10, DECIMAL, "10");
	check_label_is(-10, DECIMAL, "-10");
}
