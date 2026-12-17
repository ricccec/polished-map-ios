#include <string>

#include "doctest.h"

#pragma warning(push, 0)
#include <FL/Fl_Input.H>
#pragma warning(pop)

#include "hex-spinner.h"

static const int SPINNER_CHILD_COUNT = 3;
static const int INPUT_CHILD_INDEX = 0;
static const int SPINNER_X = 0;
static const int SPINNER_Y = 0;
static const int SPINNER_WIDTH = 60;
static const int SPINNER_HEIGHT = 24;
static const int THREE_DIGIT_MAXIMUM = 0xFFF;

static void count_callback(Fl_Widget *, void *counter) {
	int *calls = (int *)counter;
	(*calls)++;
}

static Fl_Input *input_of(Hex_Spinner &spinner) {
	REQUIRE(spinner.children() == SPINNER_CHILD_COUNT);
	Fl_Input *input = dynamic_cast<Fl_Input *>(spinner.child(INPUT_CHILD_INDEX));
	REQUIRE(input != NULL);
	return input;
}

static void type_text(Hex_Spinner &spinner, const char *text) {
	Fl_Input *input = input_of(spinner);
	input->value(text);
	input->do_callback();
}

static void check_edit_shows(Hex_Spinner &spinner, const char *typed, const char *shown, int value) {
	const std::string typed_text = typed;
	INFO("typed: '" << typed_text << "'");
	type_text(spinner, typed);
	const std::string text = input_of(spinner)->value();
	CHECK(text == std::string(shown));
	CHECK(spinner.value() == value);
}

TEST_CASE("a typed digit is shown padded to the spinner's format" * doctest::should_fail()
	* doctest::description("an in-range typed value is re-shown in the format")) {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	check_edit_shows(spinner, "3", "03", 3);
}

TEST_CASE("a typed lower-case digit is shown upper-case in the spinner's format" * doctest::should_fail()
	* doctest::description("an in-range typed value is re-shown in the format")) {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	check_edit_shows(spinner, "a", "0A", 10);
}

TEST_CASE("a typed plus sign is dropped when the value is shown" * doctest::should_fail()
	* doctest::description("an in-range typed value is re-shown in the format")) {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	check_edit_shows(spinner, "+5", "05", 5);
}

TEST_CASE("an emptied input shows zero in the spinner's format" * doctest::should_fail()
	* doctest::description("an in-range typed value is re-shown in the format")) {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	check_edit_shows(spinner, "", "00", 0);
}

TEST_CASE("a typed value is shown in the format the spinner was given" * doctest::should_fail()
	* doctest::description("an in-range typed value is re-shown in the spinner's own format")) {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	spinner.range(0, THREE_DIGIT_MAXIMUM);
	spinner.format("%03X");
	check_edit_shows(spinner, "a", "00A", 10);
}

TEST_CASE("a typed value above the maximum is clamped and shown as the maximum") {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	check_edit_shows(spinner, "1FF", "FF", 0xFF);
}

TEST_CASE("a typed value below the minimum is clamped and shown as the minimum") {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	check_edit_shows(spinner, "-5", "00", 0);
}

TEST_CASE("the spinner's callback runs once per typed edit") {
	Hex_Spinner spinner(SPINNER_X, SPINNER_Y, SPINNER_WIDTH, SPINNER_HEIGHT);
	int calls = 0;
	spinner.callback(count_callback, &calls);
	type_text(spinner, "3");
	CHECK(calls == 1);
	type_text(spinner, "1FF");
	CHECK(calls == 2);
	type_text(spinner, "-5");
	CHECK(calls == 3);
}
