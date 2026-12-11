#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "doctest.h"

#include "option-dialogs.h"

namespace fs = std::filesystem;

static const int DEFAULT_WIDTH = 10;
static const int DEFAULT_HEIGHT = 9;
static const int BYTE_SIZE_CHOICE_WIDTH = 5;
static const int BYTE_SIZE_CHOICE_HEIGHT = 4;
static const size_t BLK_BYTE_COUNT = BYTE_SIZE_CHOICE_WIDTH * BYTE_SIZE_CHOICE_HEIGHT;
static const char *const BLK_NAME = "Foo.blk";
static const char *const MALFORMED_LINES[] = {
	"\tmap_const FOO, 3",
	"\tmap_const FOO, 3, x",
	"\tmap_const FOO, x, 4",
	"\tmap_const FOO, 3 4",
	"\tmap_const FOO",
};

class Project_Folder {
	fs::path root;
public:
	Project_Folder() : root(fs::temp_directory_path() / "polished-map-size-test") {
		fs::remove_all(root);
		fs::create_directories(root / "constants");
	}
	~Project_Folder() { fs::remove_all(root); }
	std::string directory() const { return root.string() + "/"; }
	std::string blk_path() const { return directory() + BLK_NAME; }
	void write_constants(const std::string &text) const {
		std::ofstream out(root / "constants" / "map_constants.asm", std::ios::binary);
		out << text << "\n";
	}
	void write_blk_of(size_t bytes) const {
		std::ofstream out(blk_path(), std::ios::binary);
		out << std::string(bytes, '\0');
	}
};

struct Dialog_Size {
	int width, height;
};

static Dialog_Size size_chosen_for(const Project_Folder &project) {
	std::unique_ptr<Map_Options_Dialog> dialog(new Map_Options_Dialog("New Map"));
	Map_Attributes attrs;
	const std::string blk = project.blk_path();
	const std::string directory = project.directory();
	dialog->limit_blk_options(blk.c_str(), directory.c_str(), attrs);
	Dialog_Size chosen = {dialog->map_width(), dialog->map_height()};
	return chosen;
}

static void check_size_chosen_for_line(const std::string &line, int width, int height) {
	INFO("line: " << line);
	Project_Folder project;
	project.write_constants(line);
	const Dialog_Size chosen = size_chosen_for(project);
	CHECK_EQ(chosen.width, width);
	CHECK_EQ(chosen.height, height);
}

TEST_CASE("a map constant sets the width and height of the dialog") {
	check_size_chosen_for_line("\tmap_const FOO, 3, 4", 3, 4);
}

TEST_CASE("a pokered map constant gives the height first") {
	check_size_chosen_for_line("\tmapconst FOO, 4, 3", 3, 4);
	check_size_chosen_for_line("\tmapgroup FOO, 4, 3", 3, 4);
}

TEST_CASE("a malformed map constant leaves the default size when the file has no size") {
	for (const char *line : MALFORMED_LINES) {
		check_size_chosen_for_line(line, DEFAULT_WIDTH, DEFAULT_HEIGHT);
	}
}

TEST_CASE("a malformed map constant keeps the sizes taken from the file's byte size") {
	Project_Folder project;
	project.write_constants("\tmap_const FOO, 3");
	project.write_blk_of(BLK_BYTE_COUNT);
	const Dialog_Size chosen = size_chosen_for(project);
	CHECK_EQ(chosen.width, BYTE_SIZE_CHOICE_WIDTH);
	CHECK_EQ(chosen.height, BYTE_SIZE_CHOICE_HEIGHT);
}

TEST_CASE("the map constant of another map is ignored") {
	check_size_chosen_for_line("\tmap_const BAR, 3, 4\n\tmap_const FOO, 5, 6", 5, 6);
}
