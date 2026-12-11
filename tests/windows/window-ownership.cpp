#include <sanitizer/allocator_interface.h>
#include <sanitizer/common_interface_defs.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#pragma warning(push, 0)
#include <FL/Fl_Device.H>
#include <FL/fl_draw.H>
#pragma warning(pop)

#include "doctest.h"

#include "block-window.h"
#include "help-window.h"
#include "option-dialogs.h"
#include "palette-window.h"
#include "preferences.h"
#include "roof-window.h"
#include "tileset-window.h"
#include "version.h"

static const int EXIT_CODE_SURVIVED = 10;
static const int EXIT_CODE_ALLOCATION_LEFT_BEHIND = 11;
static const int EXIT_CODE_NOTHING_LEFT_BEHIND = 12;
static const int WARM_UP_ROUNDS = 2;
static const int WINDOW_X = 0;
static const int WINDOW_Y = 0;
static const int HELP_WIDTH = 300;
static const int HELP_HEIGHT = 200;
static const char *const DIALOG_TITLE = "Dialog";
static const char *const SANITIZER_REPORT_NAME = "polishedmap-test-window-ownership-report";
static const char *const PREFERENCES_FOLDER_NAME = "polishedmap-test-window-ownership-preferences";
static const char *const FAKE_PROGRAM_NAME = "polishedmap-tests";
static const int WARM_UP_FONT_SIZE = 12;

typedef void (*WindowLifeCycle)(void);

struct WindowRow {
	const char *name;
	WindowLifeCycle life_cycle;
};

struct ChildOutcome {
	bool crashed;
	int exit_code;
};

static void create_initialize_and_destroy_help_window() {
	Help_Window *window = new Help_Window(WINDOW_X, WINDOW_Y, HELP_WIDTH, HELP_HEIGHT);
	window->initialize();
	delete window;
}

static void create_initialize_and_destroy_roof_window() {
	Roof_Window *window = new Roof_Window(WINDOW_X, WINDOW_Y);
	window->update_icons();
	delete window;
}

static void create_initialize_and_destroy_block_window() {
	Block_Window *window = new Block_Window(WINDOW_X, WINDOW_Y);
	window->update_icons();
	delete window;
}

static void create_initialize_and_destroy_tileset_window() {
	Tileset_Window *window = new Tileset_Window(WINDOW_X, WINDOW_Y);
	window->update_icons();
	delete window;
}

static void create_initialize_and_destroy_palette_window() {
	Palette_Window *window = new Palette_Window(WINDOW_X, WINDOW_Y);
	window->initialize();
	delete window;
}

static void create_initialize_and_destroy_monochrome_palette_window() {
	Monochrome_Palette_Window *window = new Monochrome_Palette_Window(WINDOW_X, WINDOW_Y);
	window->initialize();
	delete window;
}

static void create_initialize_and_destroy_map_options_dialog() {
	Map_Options_Dialog *dialog = new Map_Options_Dialog(DIALOG_TITLE);
	dialog->initialize();
	delete dialog;
}

static void create_initialize_and_destroy_resize_dialog() {
	Resize_Dialog *dialog = new Resize_Dialog(DIALOG_TITLE);
	dialog->initialize();
	delete dialog;
}

static void create_initialize_and_destroy_add_sub_dialog() {
	Add_Sub_Dialog *dialog = new Add_Sub_Dialog(DIALOG_TITLE);
	dialog->initialize();
	delete dialog;
}

static void create_initialize_and_destroy_overworld_map_size_dialog() {
	Overworld_Map_Size_Dialog *dialog = new Overworld_Map_Size_Dialog(DIALOG_TITLE);
	dialog->initialize();
	delete dialog;
}

static void create_initialize_and_destroy_tileset_options_dialog() {
	Tileset_Options_Dialog *dialog = new Tileset_Options_Dialog(DIALOG_TITLE, NULL);
	dialog->initialize();
	delete dialog;
}

static void create_initialize_and_destroy_roof_options_dialog() {
	Roof_Options_Dialog *dialog = new Roof_Options_Dialog(DIALOG_TITLE, NULL);
	dialog->initialize();
	delete dialog;
}

static void create_initialize_and_destroy_event_options_dialog() {
	Event_Options_Dialog *dialog = new Event_Options_Dialog(DIALOG_TITLE);
	dialog->initialize();
	delete dialog;
}

static void create_initialize_and_destroy_print_options_dialog() {
	Print_Options_Dialog *dialog = new Print_Options_Dialog(DIALOG_TITLE);
	dialog->initialize();
	delete dialog;
}

static std::filesystem::path preferences_folder() {
	return std::filesystem::temp_directory_path() / PREFERENCES_FOLDER_NAME;
}

static void create_preferences_folder_with_empty_preferences_file() {
	std::filesystem::create_directories(preferences_folder());
	std::string file_name = std::string(PROGRAM_EXE_NAME) + PREFS_EXT;
	std::ofstream preferences_file(preferences_folder() / file_name);
}

static void initialize_preferences_from_temporary_folder() {
	std::string fake_program = (preferences_folder() / FAKE_PROGRAM_NAME).string();
	Preferences::initialize(fake_program.c_str());
}

// A forked child on macOS may not touch Cocoa classes its parent has not already used, so the parent
// loads a font before forking. On Linux the same call needs an open display, which the tests lack.
static void load_font_in_parent_on_macos() {
#ifdef __APPLE__
	fl_font(FL_HELVETICA, WARM_UP_FONT_SIZE);
#endif
}

static void remove_sanitizer_reports() {
	std::filesystem::path folder = std::filesystem::temp_directory_path();
	for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(folder)) {
		std::string name = entry.path().filename().string();
		if (name.rfind(SANITIZER_REPORT_NAME, 0) == 0) { std::filesystem::remove(entry.path()); }
	}
}

static int run_life_cycle_once(WindowLifeCycle life_cycle) {
	life_cycle();
	return EXIT_CODE_SURVIVED;
}

static int run_life_cycle_and_measure_allocations(WindowLifeCycle life_cycle) {
	for (int round = 0; round < WARM_UP_ROUNDS; round++) { life_cycle(); }
	size_t bytes_before = __sanitizer_get_current_allocated_bytes();
	life_cycle();
	size_t bytes_after = __sanitizer_get_current_allocated_bytes();
	return bytes_after == bytes_before ? EXIT_CODE_NOTHING_LEFT_BEHIND : EXIT_CODE_ALLOCATION_LEFT_BEHIND;
}

static ChildOutcome run_in_child(WindowLifeCycle life_cycle, bool measure_allocations) {
	std::string report_path = (std::filesystem::temp_directory_path() / SANITIZER_REPORT_NAME).string();
	create_preferences_folder_with_empty_preferences_file();
	Fl_Display_Device::display_device();
	load_font_in_parent_on_macos();
	fflush(stdout);
	fflush(stderr);
	pid_t child = fork();
	if (child == 0) {
		signal(SIGABRT, SIG_DFL);
		signal(SIGSEGV, SIG_DFL);
		__sanitizer_set_report_path(report_path.c_str());
		Fl_Display_Device::display_device();
		initialize_preferences_from_temporary_folder();
		int exit_code = measure_allocations ? run_life_cycle_and_measure_allocations(life_cycle) : run_life_cycle_once(life_cycle);
		_exit(exit_code);
	}
	int status = 0;
	waitpid(child, &status, 0);
	remove_sanitizer_reports();
	std::filesystem::remove_all(preferences_folder());
	ChildOutcome outcome{true, 0};
	if (WIFEXITED(status)) {
		outcome.crashed = false;
		outcome.exit_code = WEXITSTATUS(status);
	}
	return outcome;
}

static void check_destroyed_without_crash(const WindowRow &row) {
	INFO(std::string(row.name));
	ChildOutcome outcome = run_in_child(row.life_cycle, false);
	CHECK_FALSE(outcome.crashed);
}

static const WindowRow HELP_WINDOW = {"help window", create_initialize_and_destroy_help_window};
static const WindowRow ROOF_WINDOW = {"roof window", create_initialize_and_destroy_roof_window};
static const WindowRow BLOCK_WINDOW = {"block window", create_initialize_and_destroy_block_window};
static const WindowRow TILESET_WINDOW = {"tileset window", create_initialize_and_destroy_tileset_window};
static const WindowRow PALETTE_WINDOW = {"palette window", create_initialize_and_destroy_palette_window};
static const WindowRow MONOCHROME_PALETTE_WINDOW = {"monochrome palette window", create_initialize_and_destroy_monochrome_palette_window};

static const std::vector<WindowRow> OPTION_DIALOGS = {
	{"map options dialog", create_initialize_and_destroy_map_options_dialog},
	{"resize dialog", create_initialize_and_destroy_resize_dialog},
	{"add and subtract dialog", create_initialize_and_destroy_add_sub_dialog},
	{"overworld map size dialog", create_initialize_and_destroy_overworld_map_size_dialog},
	{"tileset options dialog", create_initialize_and_destroy_tileset_options_dialog},
	{"roof options dialog", create_initialize_and_destroy_roof_options_dialog},
	{"event options dialog", create_initialize_and_destroy_event_options_dialog},
	{"print options dialog", create_initialize_and_destroy_print_options_dialog},
};

static std::vector<WindowRow> every_window_and_dialog() {
	std::vector<WindowRow> rows = {HELP_WINDOW, ROOF_WINDOW, BLOCK_WINDOW, TILESET_WINDOW, PALETTE_WINDOW, MONOCHROME_PALETTE_WINDOW};
	rows.insert(rows.end(), OPTION_DIALOGS.begin(), OPTION_DIALOGS.end());
	return rows;
}

TEST_CASE("a help window is destroyed without a double delete" * doctest::should_fail()) {
	check_destroyed_without_crash(HELP_WINDOW);
}

TEST_CASE("a roof window is destroyed without a double delete" * doctest::should_fail()) {
	check_destroyed_without_crash(ROOF_WINDOW);
}

TEST_CASE("a block window is destroyed without a double delete" * doctest::should_fail()) {
	check_destroyed_without_crash(BLOCK_WINDOW);
}

TEST_CASE("a tileset window is destroyed without a double delete" * doctest::should_fail()) {
	check_destroyed_without_crash(TILESET_WINDOW);
}

TEST_CASE("a palette window is destroyed without a double delete" * doctest::should_fail()) {
	check_destroyed_without_crash(PALETTE_WINDOW);
}

TEST_CASE("a monochrome palette window is destroyed without a double delete" * doctest::should_fail()) {
	check_destroyed_without_crash(MONOCHROME_PALETTE_WINDOW);
}

TEST_CASE("an option dialog is destroyed without a double delete" * doctest::should_fail()) {
	for (const WindowRow &row : OPTION_DIALOGS) { check_destroyed_without_crash(row); }
}

TEST_CASE("destroying a window frees everything it allocated" * doctest::should_fail()) {
	for (const WindowRow &row : every_window_and_dialog()) {
		INFO(std::string(row.name));
		ChildOutcome outcome = run_in_child(row.life_cycle, true);
		CHECK_FALSE(outcome.crashed);
		if (!outcome.crashed) { CHECK(outcome.exit_code == EXIT_CODE_NOTHING_LEFT_BEHIND); }
	}
}
