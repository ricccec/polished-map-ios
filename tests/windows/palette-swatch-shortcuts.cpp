#include <memory>

#include <FL/Fl.H>
#include <FL/Fl_Group.H>

#include "doctest.h"

#include "colors.h"
#include "palette-window.h"

static const int SHORTCUT_STATE = FL_COMMAND;
static const int KEY_COPY = 'c';
static const int KEY_PASTE = 'v';
static const int KEY_SWAP = 'x';

static const int WINDOW_SIZE = 200;
static const int SWATCH_SIZE = 20;
static const int SWATCH_X = 10;
static const int SWATCH_Y = 10;
static const int SWATCH_SPACING = 24;
static const int INPUTS_OFFSET = 100;
static const int INPUTS_SLIDER_SIZE = 80;
static const int BUTTONS_OFFSET = 10;
static const int BUTTONS_Y = 150;

struct Channels5 {
	uchar red, green, blue;
};

static const Channels5 RED_COLOR = {31, 0, 0};
static const Channels5 GREEN_COLOR = {0, 31, 0};
static const Channels5 BLUE_COLOR = {0, 0, 31};

static Fl_Color fl_color_from(const Channels5 &channels) {
	return fl_rgb_color(RGB5C(channels.red), RGB5C(channels.green), RGB5C(channels.blue));
}

static Channels5 channels_of(Fl_Color color) {
	uchar red, green, blue;
	Fl::get_color(color, red, green, blue);
	Channels5 channels = {CRGB5(red), CRGB5(green), CRGB5(blue)};
	return channels;
}

static bool same_channels(const Channels5 &a, const Channels5 &b) {
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

static std::string describe(const Channels5 &channels) {
	return "(" + std::to_string(channels.red) + "," + std::to_string(channels.green) + "," + std::to_string(channels.blue) + ")";
}

class FltkEventScope {
	int number, keysym, state, length;
	char *text;
public:
	FltkEventScope() : number(Fl::e_number), keysym(Fl::e_keysym), state(Fl::e_state), length(Fl::e_length), text(Fl::e_text) {}
	~FltkEventScope() {
		Fl::e_number = number;
		Fl::e_keysym = keysym;
		Fl::e_state = state;
		Fl::e_length = length;
		Fl::e_text = text;
	}
};

class Swatch_Test_Window : public Abstract_Palette_Window {
	Color_Button *_first, *_second;
public:
	Swatch_Test_Window() : Abstract_Palette_Window(0, 0), _first(NULL), _second(NULL) {
		initialize();
	}
	Color_Button *first(void) { return _first; }
	Color_Button *second(void) { return _second; }
	const uchar *clipboard(void) const { return _clipboard; }
	bool copied(void) const { return _copied; }
	Color_Button *chosen(void) { return _chosen; }
	Color_Button *selected(void) { return _selected; }
	void apply_modifications(void) {}
	void send_key(int event, int key) {
		static char key_text[2] = {};
		key_text[0] = (char)key;
		Fl::e_number = event;
		Fl::e_keysym = key;
		Fl::e_state = SHORTCUT_STATE;
		Fl::e_text = key_text;
		Fl::e_length = 1;
		_window->handle(event);
	}
	void give_colors_and_copy_the_second(const Channels5 &first_color, const Channels5 &second_color) {
		_first->color(fl_color_from(first_color));
		_second->color(fl_color_from(second_color));
		select(_second);
		send_key(FL_KEYBOARD, KEY_COPY);
		select(_first);
	}
private:
	void initial_setup(void) {
		_window = new Swatch_Window(0, 0, WINDOW_SIZE, WINDOW_SIZE);
		_color_group = new Fl_Group(SWATCH_X, SWATCH_Y, 2 * SWATCH_SPACING, SWATCH_SPACING);
		_color_group->end();
		initialize_inputs(INPUTS_OFFSET, SWATCH_Y, INPUTS_SLIDER_SIZE, BUTTONS_OFFSET, BUTTONS_Y);
		_color_group->begin();
		_first = new Color_Button(SWATCH_X, SWATCH_Y, SWATCH_SIZE);
		_first->callback((Fl_Callback *)select_color_cb, this);
		_second = new Color_Button(SWATCH_X + SWATCH_SPACING, SWATCH_Y, SWATCH_SIZE);
		_second->callback((Fl_Callback *)select_color_cb, this);
		_color_group->end();
	}
	void refresh(void) {}
};

static void check_colors_are(Swatch_Test_Window &window, const Channels5 &first_color, const Channels5 &second_color) {
	Channels5 first_now = channels_of(window.first()->color());
	Channels5 second_now = channels_of(window.second()->color());
	CHECK_MESSAGE(same_channels(first_now, first_color), "first colour is ", describe(first_now), ", expected ", describe(first_color));
	CHECK_MESSAGE(same_channels(second_now, second_color), "second colour is ", describe(second_now), ", expected ", describe(second_color));
}

TEST_CASE("holding Ctrl+X in the swatch window swaps the two colours once") {
	INFO("first red selected, second green copied, press then key repeat");
	FltkEventScope scope;
	Swatch_Test_Window window;
	window.give_colors_and_copy_the_second(RED_COLOR, GREEN_COLOR);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	check_colors_are(window, GREEN_COLOR, RED_COLOR);
}

TEST_CASE("a second key repeat of Ctrl+X in the swatch window does not swap again") {
	INFO("first red selected, second green copied, press then two key repeats");
	FltkEventScope scope;
	Swatch_Test_Window window;
	window.give_colors_and_copy_the_second(RED_COLOR, GREEN_COLOR);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	check_colors_are(window, GREEN_COLOR, RED_COLOR);
}

TEST_CASE("releasing Ctrl+X in the swatch window does not swap again") {
	INFO("first red selected, second green copied, press then release");
	FltkEventScope scope;
	Swatch_Test_Window window;
	window.give_colors_and_copy_the_second(RED_COLOR, GREEN_COLOR);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	window.send_key(FL_KEYUP, KEY_SWAP);
	check_colors_are(window, GREEN_COLOR, RED_COLOR);
}

TEST_CASE("pressing Ctrl+X again after releasing it swaps again") {
	INFO("first red selected, second green copied, press, release, press");
	FltkEventScope scope;
	Swatch_Test_Window window;
	window.give_colors_and_copy_the_second(RED_COLOR, GREEN_COLOR);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	window.send_key(FL_KEYUP, KEY_SWAP);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	check_colors_are(window, RED_COLOR, GREEN_COLOR);
}

TEST_CASE("Ctrl+X swaps the selected and the chosen colours") {
	INFO("first red selected, second green copied, one press");
	FltkEventScope scope;
	Swatch_Test_Window window;
	window.give_colors_and_copy_the_second(RED_COLOR, GREEN_COLOR);
	window.send_key(FL_KEYBOARD, KEY_SWAP);
	check_colors_are(window, GREEN_COLOR, RED_COLOR);
}

TEST_CASE("Ctrl+C in the swatch window copies the selected colour") {
	INFO("first red selected, second green");
	FltkEventScope scope;
	Swatch_Test_Window window;
	window.first()->color(fl_color_from(RED_COLOR));
	window.second()->color(fl_color_from(GREEN_COLOR));
	window.select(window.first());
	window.send_key(FL_KEYBOARD, KEY_COPY);
	CHECK_MESSAGE(window.copied(), "the copied flag is not set");
	CHECK_MESSAGE(window.chosen() == window.first(), "the chosen button is not the selected one");
	const uchar *clipboard = window.clipboard();
	Channels5 copied = {clipboard[0], clipboard[1], clipboard[2]};
	CHECK_MESSAGE(same_channels(copied, RED_COLOR), "clipboard is ", describe(copied), ", expected ", describe(RED_COLOR));
}

TEST_CASE("Ctrl+V in the swatch window pastes the copied colour onto the selected button") {
	INFO("second green copied, first blue selected");
	FltkEventScope scope;
	Swatch_Test_Window window;
	window.give_colors_and_copy_the_second(BLUE_COLOR, GREEN_COLOR);
	window.send_key(FL_KEYBOARD, KEY_PASTE);
	check_colors_are(window, GREEN_COLOR, GREEN_COLOR);
}

TEST_CASE("the debounce of one swatch window does not block another") {
	INFO("two windows, Ctrl+X pressed in the first and not released, then in the second");
	FltkEventScope scope;
	Swatch_Test_Window first_window;
	Swatch_Test_Window second_window;
	first_window.give_colors_and_copy_the_second(RED_COLOR, GREEN_COLOR);
	second_window.give_colors_and_copy_the_second(RED_COLOR, GREEN_COLOR);
	first_window.send_key(FL_KEYBOARD, KEY_SWAP);
	second_window.send_key(FL_KEYBOARD, KEY_SWAP);
	check_colors_are(second_window, GREEN_COLOR, RED_COLOR);
}
