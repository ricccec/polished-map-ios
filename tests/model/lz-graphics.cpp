#include <sanitizer/common_interface_defs.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "doctest.h"

#include "tiled-image.h"

using Stream = std::vector<uchar>;
using Result = Tiled_Image::Result;

static const size_t OUTPUT_LIMIT = 4096;
static const size_t LONG_COMMAND_MAX_LENGTH = 1024;
static const size_t FULL_TILE_COUNT = 256;
static const size_t BYTES_PER_TILE_ROW = 2;
static const size_t TILE_ROWS = 8;
static const size_t PIXELS_PER_TILE_ROW = 8;
static const int EXIT_CODE_RESULT_OFFSET = 10;
static const int SHORT_COMMAND_SHIFT = 5;
static const int LONG_COMMAND_SHIFT = 2;
static const int LONG_COMMAND_TAG = 0xe0;
static const int LONG_LENGTH_HIGH_MASK = 0x03;
static const int LONG_LENGTH_HIGH_SHIFT = 8;
static const int BYTE_MASK = 0xff;
static const int RELATIVE_FORM_FLAG = 0x80;
static const uchar END_MARKER = 0xff;
static const char *const STREAM_FILE_NAME = "polishedmap-test-lz-graphics.2bpp.lz";
static const char *const SANITIZER_REPORT_NAME = "polishedmap-test-lz-graphics-report";

enum LzCommand { LITERAL, ITERATE, ALTERNATE, BLANK, REPEAT, FLIP, REVERSE, NESTED_LONG };

struct ChildOutcome {
	bool crashed;
	Result result;
};

struct NamedStream {
	const char *name;
	Stream stream;
};

static Stream short_command(LzCommand command, size_t length, const Stream &parameters) {
	Stream bytes;
	bytes.push_back((uchar)((command << SHORT_COMMAND_SHIFT) | (length - 1)));
	bytes.insert(bytes.end(), parameters.begin(), parameters.end());
	return bytes;
}

static Stream long_command(LzCommand command, size_t length, const Stream &parameters) {
	size_t encoded_length = length - 1;
	Stream bytes;
	bytes.push_back((uchar)(LONG_COMMAND_TAG | (command << LONG_COMMAND_SHIFT) |
		((encoded_length >> LONG_LENGTH_HIGH_SHIFT) & LONG_LENGTH_HIGH_MASK)));
	bytes.push_back((uchar)(encoded_length & BYTE_MASK));
	bytes.insert(bytes.end(), parameters.begin(), parameters.end());
	return bytes;
}

static Stream concatenated(std::initializer_list<Stream> parts) {
	Stream bytes;
	for (const Stream &part : parts) {
		bytes.insert(bytes.end(), part.begin(), part.end());
	}
	return bytes;
}

static Stream end_marker() { return Stream{END_MARKER}; }

static Stream absolute_offset(size_t offset) {
	return Stream{(uchar)(offset >> LONG_LENGTH_HIGH_SHIFT), (uchar)(offset & BYTE_MASK)};
}

static Stream relative_offset(size_t distance_back_minus_one) {
	return Stream{(uchar)(RELATIVE_FORM_FLAG | distance_back_minus_one)};
}

static Stream three_long_blanks() {
	Stream blank = long_command(BLANK, LONG_COMMAND_MAX_LENGTH, {});
	return concatenated({blank, blank, blank});
}

static Stream fill_all_but_one_byte() {
	Stream last_blank = long_command(BLANK, LONG_COMMAND_MAX_LENGTH - 1, {});
	return concatenated({three_long_blanks(), last_blank});
}

class TemporaryStreamFile {
	std::filesystem::path file_path;
public:
	explicit TemporaryStreamFile(const Stream &bytes) :
		file_path(std::filesystem::temp_directory_path() / STREAM_FILE_NAME) {
		std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
		out.write((const char *)bytes.data(), (std::streamsize)bytes.size());
	}
	~TemporaryStreamFile() { std::filesystem::remove(file_path); }
	std::string path() const { return file_path.string(); }
};

static void remove_sanitizer_reports() {
	std::filesystem::path folder = std::filesystem::temp_directory_path();
	for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(folder)) {
		std::string name = entry.path().filename().string();
		if (name.rfind(SANITIZER_REPORT_NAME, 0) == 0) { std::filesystem::remove(entry.path()); }
	}
}

static ChildOutcome decode_in_child_process(const Stream &bytes) {
	TemporaryStreamFile file(bytes);
	std::string report_path = (std::filesystem::temp_directory_path() / SANITIZER_REPORT_NAME).string();
	fflush(stdout);
	fflush(stderr);
	pid_t child = fork();
	if (child == 0) {
		signal(SIGABRT, SIG_DFL);
		signal(SIGSEGV, SIG_DFL);
		__sanitizer_set_report_path(report_path.c_str());
		Tiled_Image image(file.path().c_str());
		_exit(EXIT_CODE_RESULT_OFFSET + (int)image.result());
	}
	int status = 0;
	waitpid(child, &status, 0);
	remove_sanitizer_reports();
	ChildOutcome outcome{true, Result::IMG_NULL};
	if (WIFEXITED(status)) {
		outcome.crashed = false;
		outcome.result = (Result)(WEXITSTATUS(status) - EXIT_CODE_RESULT_OFFSET);
	}
	return outcome;
}

static size_t count_tiles_in_parent(const Stream &bytes) {
	TemporaryStreamFile file(bytes);
	Tiled_Image image(file.path().c_str());
	return image.num_tiles();
}

static uchar rebuild_byte_from_hues(const Tiled_Image &image, size_t k) {
	size_t tile = k / (BYTES_PER_TILE_ROW * TILE_ROWS);
	size_t row = (k % (BYTES_PER_TILE_ROW * TILE_ROWS)) / BYTES_PER_TILE_ROW;
	size_t plane = k % BYTES_PER_TILE_ROW;
	int rebuilt = 0;
	for (size_t x = 0; x < PIXELS_PER_TILE_ROW; x++) {
		int hue = (int)image.tile_hue(tile, x, row);
		int bit = plane == 0 ? (hue >> 1) & 1 : hue & 1;
		rebuilt |= bit << (PIXELS_PER_TILE_ROW - 1 - x);
	}
	return (uchar)rebuilt;
}

static void check_every_row_is_rejected_with(const std::vector<NamedStream> &rows, Result expected) {
	for (const NamedStream &row : rows) {
		INFO(std::string(row.name));
		ChildOutcome outcome = decode_in_child_process(row.stream);
		CHECK_FALSE(outcome.crashed);
		CHECK(outcome.result == expected);
		if (!outcome.crashed) { CHECK(count_tiles_in_parent(row.stream) == 0); }
	}
}

TEST_CASE("a .2bpp.lz stream that ends inside a command is too short"
	* doctest::should_fail()
	* doctest::description("D15: a truncated stream reports IMG_TOO_SHORT without a read past the file")) {
	Stream one_byte_literal = short_command(LITERAL, 1, {0x11});
	std::vector<NamedStream> rows = {
		{"the empty file", {}},
		{"a literal of 3 with 2 data bytes", short_command(LITERAL, 3, {0x11, 0x22})},
		{"a blank without the end marker", short_command(BLANK, 1, {})},
		{"a literal with no data byte", short_command(LITERAL, 1, {})},
		{"a long command with no length byte", Stream{LONG_COMMAND_TAG}},
		{"a repeat with no offset byte", concatenated({one_byte_literal, short_command(REPEAT, 1, {})})},
		{"a repeat with half an absolute offset", concatenated({one_byte_literal, short_command(REPEAT, 1, {0x00})})},
		{"an iterate with no value", short_command(ITERATE, 1, {})},
		{"an alternate with one of its two values", short_command(ALTERNATE, 2, {0x05})},
	};
	check_every_row_is_rejected_with(rows, Result::IMG_TOO_SHORT);
}

TEST_CASE("a .2bpp.lz command that would write past the output is too large"
	* doctest::should_fail()
	* doctest::description("D15: a command crossing the output limit reports IMG_TOO_LARGE")) {
	Stream fill = fill_all_but_one_byte();
	Stream end = end_marker();
	std::vector<NamedStream> rows = {
		{"a literal", concatenated({fill, short_command(LITERAL, 2, {0x11, 0x22}), end})},
		{"an iterate", concatenated({fill, short_command(ITERATE, 2, {0x11}), end})},
		{"an alternate", concatenated({fill, short_command(ALTERNATE, 2, {0x11, 0x22}), end})},
		{"a blank", concatenated({fill, short_command(BLANK, 2, {}), end})},
		{"a repeat", concatenated({fill, short_command(REPEAT, 2, absolute_offset(0)), end})},
		{"a flip", concatenated({fill, short_command(FLIP, 2, absolute_offset(0)), end})},
		{"a reverse", concatenated({fill, short_command(REVERSE, 2, absolute_offset(5)), end})},
		{"a blank that crosses after a one byte blank",
			concatenated({short_command(BLANK, 1, {}), three_long_blanks(),
				long_command(BLANK, LONG_COMMAND_MAX_LENGTH, {}), end})},
	};
	check_every_row_is_rejected_with(rows, Result::IMG_TOO_LARGE);
}

static std::vector<NamedStream> back_reference_rows(LzCommand command, const char *const names[4]) {
	Stream two_literals = short_command(LITERAL, 2, {0x11, 0x22});
	Stream end = end_marker();
	return {
		{names[0], concatenated({short_command(command, 2, absolute_offset(16)), end})},
		{names[1], concatenated({two_literals, short_command(command, 2, absolute_offset(2)), end})},
		{names[2], concatenated({short_command(command, 2, relative_offset(5)), end})},
		{names[3], concatenated({short_command(command, 2, absolute_offset(0x7fff)), end})},
	};
}

TEST_CASE("a .2bpp.lz back-reference outside the written bytes is a bad command"
	* doctest::should_fail()
	* doctest::description("D15: a repeat, flip or reverse reading unwritten bytes reports IMG_BAD_CMD")) {
	static const char *const repeat_names[4] = {
		"a repeat of unwritten bytes at offset 16", "a repeat at an offset equal to the marker",
		"a repeat relative to before the start", "a repeat past the output limit"};
	static const char *const flip_names[4] = {
		"a flip of unwritten bytes at offset 16", "a flip at an offset equal to the marker",
		"a flip relative to before the start", "a flip past the output limit"};
	static const char *const reverse_names[4] = {
		"a reverse of unwritten bytes at offset 16", "a reverse at an offset equal to the marker",
		"a reverse relative to before the start", "a reverse past the output limit"};
	std::vector<NamedStream> rows;
	for (const NamedStream &row : back_reference_rows(REPEAT, repeat_names)) { rows.push_back(row); }
	for (const NamedStream &row : back_reference_rows(FLIP, flip_names)) { rows.push_back(row); }
	for (const NamedStream &row : back_reference_rows(REVERSE, reverse_names)) { rows.push_back(row); }
	Stream three_literals = short_command(LITERAL, 3, {0x11, 0x22, 0x33});
	rows.push_back({"a reverse of 3 from offset 1 that runs to index -1",
		concatenated({three_literals, short_command(REVERSE, 3, absolute_offset(1)), end_marker()})});
	check_every_row_is_rejected_with(rows, Result::IMG_BAD_CMD);
}

TEST_CASE("a .2bpp.lz stream with every command decodes to the bytes it describes") {
	Stream stream = concatenated({
		short_command(LITERAL, 3, {0x11, 0x22, 0x33}),
		short_command(ITERATE, 2, {0x44}),
		short_command(ALTERNATE, 4, {0x55, 0x66}),
		short_command(BLANK, 2, {}),
		short_command(REPEAT, 3, absolute_offset(0)),
		short_command(REPEAT, 2, relative_offset(1)),
		short_command(LITERAL, 1, {0x77}),
		short_command(REPEAT, 4, absolute_offset(16)),
		short_command(FLIP, 2, absolute_offset(0)),
		short_command(FLIP, 1, relative_offset(1)),
		short_command(REVERSE, 3, absolute_offset(2)),
		short_command(REVERSE, 2, relative_offset(0)),
		end_marker(),
	});
	Stream expected = {
		0x11, 0x22, 0x33,
		0x44, 0x44,
		0x55, 0x66, 0x55, 0x66,
		0x00, 0x00,
		0x11, 0x22, 0x33,
		0x22, 0x33,
		0x77,
		0x77, 0x77, 0x77, 0x77,
		0x88, 0x44,
		0x11,
		0x33, 0x22, 0x11,
		0x11, 0x22,
	};
	expected.resize(OUTPUT_LIMIT, 0x00);
	ChildOutcome outcome = decode_in_child_process(stream);
	REQUIRE_FALSE(outcome.crashed);
	REQUIRE(outcome.result == Result::IMG_OK);
	TemporaryStreamFile file(stream);
	Tiled_Image image(file.path().c_str());
	CHECK(image.num_tiles() == FULL_TILE_COUNT);
	Stream decoded;
	for (size_t k = 0; k < OUTPUT_LIMIT; k++) { decoded.push_back(rebuild_byte_from_hues(image, k)); }
	CHECK(decoded == expected);
}

TEST_CASE("a .2bpp.lz stream that exactly fills the output is accepted") {
	Stream stream = concatenated({three_long_blanks(), long_command(BLANK, LONG_COMMAND_MAX_LENGTH, {}), end_marker()});
	ChildOutcome outcome = decode_in_child_process(stream);
	CHECK_FALSE(outcome.crashed);
	CHECK(outcome.result == Result::IMG_OK);
}

TEST_CASE("a .2bpp.lz command after the output is full is too large") {
	Stream stream = concatenated({three_long_blanks(), long_command(BLANK, LONG_COMMAND_MAX_LENGTH, {}),
		short_command(BLANK, 1, {}), end_marker()});
	ChildOutcome outcome = decode_in_child_process(stream);
	CHECK_FALSE(outcome.crashed);
	CHECK(outcome.result == Result::IMG_TOO_LARGE);
}

TEST_CASE("a long command inside a long command is a bad command") {
	Stream stream = concatenated({long_command(NESTED_LONG, 1, {}), end_marker()});
	ChildOutcome outcome = decode_in_child_process(stream);
	CHECK_FALSE(outcome.crashed);
	CHECK(outcome.result == Result::IMG_BAD_CMD);
}
