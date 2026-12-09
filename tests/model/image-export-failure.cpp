#include <cstdio>
#include <filesystem>
#include <string>

#include <dlfcn.h>
#include <png.h>
#include <sanitizer/asan_interface.h>

#include "doctest.h"

#include "image.h"

static const int EXPORTED_IMAGE_SIZE = 8;
static const int RGB_DEPTH = 3;

static int live_write_structs = 0;
static bool fail_info_struct_creation = false;

typedef png_structp (*CreateWriteStruct)(png_const_charp, png_voidp, png_error_ptr, png_error_ptr);
typedef void (*DestroyWriteStruct)(png_structpp, png_infopp);
typedef png_infop (*CreateInfoStruct)(png_const_structrp);

template <typename Function>
static Function find_next_definition(const char *name) {
	void *symbol = dlsym(RTLD_NEXT, name);
	return reinterpret_cast<Function>(symbol);
}

extern "C" png_structp png_create_write_struct(png_const_charp version, png_voidp error_ptr, png_error_ptr error_fn, png_error_ptr warning_fn) {
	static const CreateWriteStruct real = find_next_definition<CreateWriteStruct>("png_create_write_struct");
	png_structp created = real(version, error_ptr, error_fn, warning_fn);
	if (created) { live_write_structs++; }
	return created;
}

extern "C" void png_destroy_write_struct(png_structpp png_ptr_ptr, png_infopp info_ptr_ptr) {
	static const DestroyWriteStruct real = find_next_definition<DestroyWriteStruct>("png_destroy_write_struct");
	if (png_ptr_ptr && *png_ptr_ptr) { live_write_structs--; }
	real(png_ptr_ptr, info_ptr_ptr);
}

extern "C" png_infop png_create_info_struct(png_const_structrp png_ptr) {
	static const CreateInfoStruct real = find_next_definition<CreateInfoStruct>("png_create_info_struct");
	if (fail_info_struct_creation) { return NULL; }
	return real(png_ptr);
}

struct InfoStructFailureScope {
	InfoStructFailureScope() {
		live_write_structs = 0;
		fail_info_struct_creation = true;
	}
	~InfoStructFailureScope() { fail_info_struct_creation = false; }
};

static std::string build_temporary_png_path(const char *name) {
	std::filesystem::path path = std::filesystem::temp_directory_path() / name;
	return path.string();
}

static Fl_RGB_Image *build_rgb_image(uchar *pixels) {
	return new Fl_RGB_Image(pixels, EXPORTED_IMAGE_SIZE, EXPORTED_IMAGE_SIZE, RGB_DEPTH);
}

TEST_CASE("a PNG export that cannot create the info struct destroys the write struct" * doctest::should_fail()) {
	uchar *pixels = new uchar[EXPORTED_IMAGE_SIZE * EXPORTED_IMAGE_SIZE * RGB_DEPTH]();
	Fl_RGB_Image *image = build_rgb_image(pixels);
	std::string path = build_temporary_png_path("polishedmap-test-export-info-failure.png");
	Image::Result result;
	{
		InfoStructFailureScope failure;
		result = Image::write_rgb_image(path.c_str(), image);
	}

	CHECK(result == Image::Result::IMAGE_BAD_PNG);
	CHECK(live_write_structs == 0);
	delete image;
	std::remove(path.c_str());
}

TEST_CASE("a PNG export that cannot create the info struct leaves the pixels owned by the image") {
	uchar *pixels = new uchar[EXPORTED_IMAGE_SIZE * EXPORTED_IMAGE_SIZE * RGB_DEPTH]();
	Fl_RGB_Image *image = build_rgb_image(pixels);
	image->alloc_array = 1;
	std::string path = build_temporary_png_path("polishedmap-test-export-info-failure-owner.png");
	Image::Result result;
	{
		InfoStructFailureScope failure;
		result = Image::write_rgb_image(path.c_str(), image);
	}

	CHECK(result == Image::Result::IMAGE_BAD_PNG);
	REQUIRE_FALSE(__asan_address_is_poisoned(pixels));
	delete image;
	std::remove(path.c_str());
}

TEST_CASE("a successful PNG export destroys every write struct it creates") {
	uchar *pixels = new uchar[EXPORTED_IMAGE_SIZE * EXPORTED_IMAGE_SIZE * RGB_DEPTH]();
	Fl_RGB_Image *image = build_rgb_image(pixels);
	std::string path = build_temporary_png_path("polishedmap-test-export-destroys-structs.png");
	live_write_structs = 0;

	Image::Result result = Image::write_rgb_image(path.c_str(), image);

	CHECK(result == Image::Result::IMAGE_OK);
	CHECK(live_write_structs == 0);
	delete image;
	std::remove(path.c_str());
}
