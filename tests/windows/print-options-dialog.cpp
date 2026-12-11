#include <memory>

#include "doctest.h"

#include "config.h"
#include "option-dialogs.h"

struct Print_Options {
	bool grid, ids, priority, events, warp_ids;
};

static const Print_Options ALL_OFF = {false, false, false, false, false};
static const Print_Options ALL_ON = {true, true, true, true, true};
static const Print_Options MIXED_ON_FIRST = {true, false, true, false, true};
static const Print_Options MIXED_OFF_FIRST = {false, true, false, true, false};

static const bool DIALOG_CANCELED = true;
static const bool DIALOG_ACCEPTED = false;

static Print_Options print_options_in_config(void) {
	Print_Options saved;
	saved.grid = Config::print_grid();
	saved.ids = Config::print_ids();
	saved.priority = Config::print_priority();
	saved.events = Config::print_events();
	saved.warp_ids = Config::print_warp_ids();
	return saved;
}

static void put_print_options_in_config(const Print_Options &options) {
	Config::print_grid(options.grid);
	Config::print_ids(options.ids);
	Config::print_priority(options.priority);
	Config::print_events(options.events);
	Config::print_warp_ids(options.warp_ids);
}

class PrintOptionsScope {
	Print_Options previous;
public:
	PrintOptionsScope(const Print_Options &initial) : previous(print_options_in_config()) {
		put_print_options_in_config(initial);
	}
	~PrintOptionsScope() {
		put_print_options_in_config(previous);
	}
};

static std::unique_ptr<Print_Options_Dialog> build_dialog_with_boxes(const Print_Options &boxes) {
	std::unique_ptr<Print_Options_Dialog> dialog(new Print_Options_Dialog("Print"));
	dialog->initialize();
	dialog->grid(boxes.grid);
	dialog->ids(boxes.ids);
	dialog->priority(boxes.priority);
	dialog->events(boxes.events);
	dialog->warp_ids(boxes.warp_ids);
	return dialog;
}

static void check_config_options_are(const Print_Options &expected) {
	CHECK_MESSAGE(Config::print_grid() == expected.grid, "saved grid is ", Config::print_grid(), ", expected ", expected.grid);
	CHECK_MESSAGE(Config::print_ids() == expected.ids, "saved ids is ", Config::print_ids(), ", expected ", expected.ids);
	CHECK_MESSAGE(Config::print_priority() == expected.priority, "saved priority is ", Config::print_priority(), ", expected ", expected.priority);
	CHECK_MESSAGE(Config::print_events() == expected.events, "saved events is ", Config::print_events(), ", expected ", expected.events);
	CHECK_MESSAGE(Config::print_warp_ids() == expected.warp_ids, "saved warp ids is ", Config::print_warp_ids(), ", expected ", expected.warp_ids);
}

static void check_boxes_are(const Print_Options_Dialog &dialog, const Print_Options &expected) {
	CHECK_MESSAGE(dialog.grid() == expected.grid, "grid box is ", dialog.grid(), ", expected ", expected.grid);
	CHECK_MESSAGE(dialog.ids() == expected.ids, "ids box is ", dialog.ids(), ", expected ", expected.ids);
	CHECK_MESSAGE(dialog.priority() == expected.priority, "priority box is ", dialog.priority(), ", expected ", expected.priority);
	CHECK_MESSAGE(dialog.events() == expected.events, "events box is ", dialog.events(), ", expected ", expected.events);
	CHECK_MESSAGE(dialog.warp_ids() == expected.warp_ids, "warp ids box is ", dialog.warp_ids(), ", expected ", expected.warp_ids);
}

static void check_canceled_dialog_leaves_config(const Print_Options &saved, const Print_Options &edited) {
	PrintOptionsScope scope(saved);
	std::unique_ptr<Print_Options_Dialog> dialog = build_dialog_with_boxes(edited);
	dialog->canceled(DIALOG_CANCELED);
	dialog->copy_options_to_config();
	check_config_options_are(saved);
}

static void check_canceled_dialog_puts_boxes_back(const Print_Options &saved, const Print_Options &edited) {
	PrintOptionsScope scope(saved);
	std::unique_ptr<Print_Options_Dialog> dialog = build_dialog_with_boxes(edited);
	dialog->canceled(DIALOG_CANCELED);
	dialog->copy_options_to_config();
	check_boxes_are(*dialog, saved);
}

TEST_CASE("a cancelled print dialog leaves the print options as they were") {
	INFO("saved all off, boxes all on");
	check_canceled_dialog_leaves_config(ALL_OFF, ALL_ON);
}

TEST_CASE("a cancelled print dialog keeps the print options that were on") {
	INFO("saved all on, boxes all off");
	check_canceled_dialog_leaves_config(ALL_ON, ALL_OFF);
}

TEST_CASE("a cancelled print dialog puts each box back from the saved options") {
	INFO("saved all off, boxes all on");
	check_canceled_dialog_puts_boxes_back(ALL_OFF, ALL_ON);
}

TEST_CASE("a cancelled print dialog puts each box back to on when the saved options are on") {
	INFO("saved all on, boxes all off");
	check_canceled_dialog_puts_boxes_back(ALL_ON, ALL_OFF);
}

TEST_CASE("a cancelled print dialog puts each box back from its own saved option") {
	INFO("saved mixed off first, boxes mixed on first");
	check_canceled_dialog_puts_boxes_back(MIXED_OFF_FIRST, MIXED_ON_FIRST);
}

TEST_CASE("an accepted print dialog copies each option") {
	INFO("saved mixed off first, boxes mixed on first");
	PrintOptionsScope scope(MIXED_OFF_FIRST);
	std::unique_ptr<Print_Options_Dialog> dialog = build_dialog_with_boxes(MIXED_ON_FIRST);
	dialog->canceled(DIALOG_ACCEPTED);
	dialog->copy_options_to_config();
	check_config_options_are(MIXED_ON_FIRST);
}

TEST_CASE("an accepted print dialog copies the options when it was closed with Copy") {
	INFO("saved mixed off first, boxes mixed on first, copied");
	PrintOptionsScope scope(MIXED_OFF_FIRST);
	std::unique_ptr<Print_Options_Dialog> dialog = build_dialog_with_boxes(MIXED_ON_FIRST);
	dialog->copied(true);
	dialog->canceled(DIALOG_ACCEPTED);
	dialog->copy_options_to_config();
	check_config_options_are(MIXED_ON_FIRST);
}

TEST_CASE("an accepted print dialog leaves its boxes as they are") {
	INFO("saved mixed off first, boxes mixed on first");
	PrintOptionsScope scope(MIXED_OFF_FIRST);
	std::unique_ptr<Print_Options_Dialog> dialog = build_dialog_with_boxes(MIXED_ON_FIRST);
	dialog->canceled(DIALOG_ACCEPTED);
	dialog->copy_options_to_config();
	check_boxes_are(*dialog, MIXED_ON_FIRST);
}

TEST_CASE("a dialog cancelled and then accepted copies the options") {
	INFO("saved mixed off first, boxes mixed on first, cancel then accept");
	PrintOptionsScope scope(MIXED_OFF_FIRST);
	std::unique_ptr<Print_Options_Dialog> dialog = build_dialog_with_boxes(MIXED_ON_FIRST);
	dialog->canceled(DIALOG_CANCELED);
	dialog->copy_options_to_config();
	dialog->grid(MIXED_ON_FIRST.grid);
	dialog->ids(MIXED_ON_FIRST.ids);
	dialog->priority(MIXED_ON_FIRST.priority);
	dialog->events(MIXED_ON_FIRST.events);
	dialog->warp_ids(MIXED_ON_FIRST.warp_ids);
	dialog->canceled(DIALOG_ACCEPTED);
	dialog->copy_options_to_config();
	check_config_options_are(MIXED_ON_FIRST);
}
