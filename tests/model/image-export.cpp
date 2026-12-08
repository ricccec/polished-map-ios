#include <cstdio>
#include <filesystem>
#include <string>

#include <sanitizer/asan_interface.h>

#include "doctest.h"

#include "image.h"

static const int EXPORTED_IMAGE_SIZE = 8;
static const int RGB_DEPTH = 3;
static const size_t PNG_SIGNATURE_SIZE = 8;
static const unsigned char PNG_SIGNATURE[PNG_SIGNATURE_SIZE] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};

static std::string build_temporary_png_path(const char *name) {
	std::filesystem::path path = std::filesystem::temp_directory_path() / name;
	return path.string();
}

TEST_CASE("exporting an RGB image leaves the pixels owned by the image" * doctest::should_fail()) {
	uchar *pixels = new uchar[EXPORTED_IMAGE_SIZE * EXPORTED_IMAGE_SIZE * RGB_DEPTH]();
	Fl_RGB_Image *image = new Fl_RGB_Image(pixels, EXPORTED_IMAGE_SIZE, EXPORTED_IMAGE_SIZE, RGB_DEPTH);
	image->alloc_array = 1;
	std::string path = build_temporary_png_path("polishedmap-test-export-owner.png");

	Image::Result result = Image::write_rgb_image(path.c_str(), image);

	CHECK(result == Image::Result::IMAGE_OK);
	REQUIRE_FALSE(__asan_address_is_poisoned(pixels));
	delete image;
	std::remove(path.c_str());
}

TEST_CASE("exporting an RGB image writes a PNG file") {
	uchar *pixels = new uchar[EXPORTED_IMAGE_SIZE * EXPORTED_IMAGE_SIZE * RGB_DEPTH]();
	Fl_RGB_Image *image = new Fl_RGB_Image(pixels, EXPORTED_IMAGE_SIZE, EXPORTED_IMAGE_SIZE, RGB_DEPTH);
	std::string path = build_temporary_png_path("polishedmap-test-export-file.png");

	Image::Result result = Image::write_rgb_image(path.c_str(), image);

	CHECK(result == Image::Result::IMAGE_OK);
	REQUIRE(std::filesystem::exists(path));
	unsigned char header[PNG_SIGNATURE_SIZE] = {};
	FILE *file = fopen(path.c_str(), "rb");
	REQUIRE(file != nullptr);
	size_t read_count = fread(header, 1, PNG_SIGNATURE_SIZE, file);
	fclose(file);
	CHECK(read_count == PNG_SIGNATURE_SIZE);
	for (size_t i = 0; i < PNG_SIGNATURE_SIZE; i++) {
		CHECK(header[i] == PNG_SIGNATURE[i]);
	}
	std::remove(path.c_str());
	delete image;
}
