#include <set>

#include "doctest.h"

#pragma warning(push, 0)
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Image.H>
#pragma warning(pop)

#include "widgets.h"

static const int GROUP_X = 0;
static const int GROUP_Y = 0;
static const int GROUP_WIDTH = 200;
static const int GROUP_HEIGHT = 26;
static const int BUTTON_WIDTH = 24;
static const int IMAGE_SIZE = 16;
static const int IMAGE_DEPTH = 0;

static std::set<const Fl_Image *> live_images;

class Counting_Image : public Fl_Image {
public:
	Counting_Image() : Fl_Image(IMAGE_SIZE, IMAGE_SIZE, IMAGE_DEPTH) { live_images.insert(this); }
	~Counting_Image() { live_images.erase(this); }
};

// Frees every image a case left alive, so a failing case does not also leak.
struct Image_Cleanup {
	Image_Cleanup() { live_images.clear(); }
	~Image_Cleanup() {
		const std::set<const Fl_Image *> leftovers = live_images;
		for (const Fl_Image *image : leftovers) {
			delete image;
		}
	}
};

static bool is_alive(const Fl_Image *image) {
	return live_images.count(image) == 1;
}

static Fl_Button *add_button(int index) {
	Fl_Button *button = new Fl_Button(GROUP_X + index * BUTTON_WIDTH, GROUP_Y, BUTTON_WIDTH, GROUP_HEIGHT);
	return button;
}

static Counting_Image *give_deimage(Fl_Widget *widget) {
	Counting_Image *image = new Counting_Image();
	widget->deimage(image);
	return image;
}

TEST_CASE("delete_child_deimages frees the deimage of every child button and resets each pointer" * doctest::should_fail()) {
	Image_Cleanup cleanup;
	Fl_Group group(GROUP_X, GROUP_Y, GROUP_WIDTH, GROUP_HEIGHT);
	Fl_Button *buttons[3];
	for (int i = 0; i < 3; i++) {
		buttons[i] = add_button(i);
		give_deimage(buttons[i]);
	}
	group.end();
	REQUIRE(live_images.size() == 3);

	delete_child_deimages(&group);

	CHECK(live_images.size() == 0);
	for (Fl_Button *button : buttons) {
		CHECK(button->deimage() == NULL);
	}
}

TEST_CASE("delete_child_deimages frees the deimage and keeps the image of a button that has both" * doctest::should_fail()) {
	Image_Cleanup cleanup;
	Fl_Group group(GROUP_X, GROUP_Y, GROUP_WIDTH, GROUP_HEIGHT);
	Fl_Button *button = add_button(0);
	Counting_Image *image = new Counting_Image();
	button->image(image);
	Counting_Image *deimage = give_deimage(button);
	group.end();
	REQUIRE(live_images.size() == 2);

	delete_child_deimages(&group);

	CHECK_FALSE(is_alive(deimage));
	CHECK(is_alive(image));
	CHECK(button->image() == image);
}

TEST_CASE("delete_child_deimages frees only the deimage among children with and without one" * doctest::should_fail()) {
	Image_Cleanup cleanup;
	Fl_Group group(GROUP_X, GROUP_Y, GROUP_WIDTH, GROUP_HEIGHT);
	Fl_Box *box = new Fl_Box(GROUP_X, GROUP_Y, BUTTON_WIDTH, GROUP_HEIGHT);
	Fl_Button *with_deimage = add_button(1);
	Counting_Image *deimage = give_deimage(with_deimage);
	Fl_Button *without_deimage = add_button(2);
	group.end();
	REQUIRE(group.children() == 3);

	delete_child_deimages(&group);

	CHECK_FALSE(is_alive(deimage));
	CHECK(with_deimage->deimage() == NULL);
	CHECK(without_deimage->deimage() == NULL);
	CHECK(box->deimage() == NULL);
}

TEST_CASE("delete_child_deimages leaves the group and its own deimage alone" * doctest::should_fail()) {
	Image_Cleanup cleanup;
	Fl_Group group(GROUP_X, GROUP_Y, GROUP_WIDTH, GROUP_HEIGHT);
	Fl_Button *button = add_button(0);
	Counting_Image *child_deimage = give_deimage(button);
	group.end();
	Counting_Image *group_deimage = give_deimage(&group);

	delete_child_deimages(&group);

	CHECK_FALSE(is_alive(child_deimage));
	CHECK(is_alive(group_deimage));
	CHECK(group.deimage() == group_deimage);
	CHECK(group.children() == 1);
	CHECK(group.child(0) == button);
}

TEST_CASE("delete_child_deimages called twice frees each deimage once and keeps the pointers null" * doctest::should_fail()) {
	Image_Cleanup cleanup;
	Fl_Group group(GROUP_X, GROUP_Y, GROUP_WIDTH, GROUP_HEIGHT);
	Fl_Button *first = add_button(0);
	Fl_Button *second = add_button(1);
	give_deimage(first);
	give_deimage(second);
	group.end();

	delete_child_deimages(&group);
	delete_child_deimages(&group);

	CHECK(live_images.size() == 0);
	CHECK(first->deimage() == NULL);
	CHECK(second->deimage() == NULL);
}

TEST_CASE("delete_child_deimages on children whose deimage was freed by hand frees nothing twice") {
	Image_Cleanup cleanup;
	Fl_Group group(GROUP_X, GROUP_Y, GROUP_WIDTH, GROUP_HEIGHT);
	Fl_Button *button = add_button(0);
	Fl_Button *untouched = add_button(1);
	give_deimage(button);
	group.end();
	delete button->deimage();
	button->deimage(NULL);

	delete_child_deimages(&group);
	delete_child_deimages(&group);

	CHECK(live_images.size() == 0);
	CHECK(button->deimage() == NULL);
	CHECK(untouched->deimage() == NULL);
}
