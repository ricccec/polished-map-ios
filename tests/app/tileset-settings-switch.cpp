#include <functional>
#include <vector>

#include "doctest.h"

#include "config.h"
#include "tileset-settings-switch.h"

class TilesetSettingsScope {
	Tileset_Settings previous;
public:
	TilesetSettingsScope(const Tileset_Settings &initial) : previous(current_tileset_settings()) {
		Config::monochrome(initial.monochrome);
		Config::prism(initial.prism);
		Config::allow_256_tiles(initial.allow_256_tiles);
	}
	~TilesetSettingsScope() {
		Config::monochrome(previous.monochrome);
		Config::prism(previous.prism);
		Config::allow_256_tiles(previous.allow_256_tiles);
	}
};

static const bool RELOAD_COMPLETED = true;
static const bool RELOAD_CANCELED = false;

static const Tileset_Settings CRYSTAL_WITHOUT_256_TILES = {false, false, false};
static const Tileset_Settings CRYSTAL_WITH_256_TILES = {false, false, true};
static const Tileset_Settings MONOCHROME_WITH_256_TILES = {true, false, true};
static const Tileset_Settings MONOCHROME_WITHOUT_256_TILES = {true, false, false};
static const Tileset_Settings PRISM_WITHOUT_256_TILES = {false, true, false};

static Tileset_Settings requested_with_256_tiles(bool allow_256_tiles) {
	Tileset_Settings requested = current_tileset_settings();
	requested.allow_256_tiles = allow_256_tiles;
	return requested;
}

static Tileset_Settings requested_monochrome(void) {
	Tileset_Settings requested = current_tileset_settings();
	requested.monochrome = true;
	requested.prism = false;
	return requested;
}

static Tileset_Settings requested_prism(void) {
	Tileset_Settings requested = current_tileset_settings();
	requested.prism = true;
	requested.monochrome = false;
	return requested;
}

static Tileset_Settings requested_crystal(void) {
	Tileset_Settings requested = current_tileset_settings();
	requested.monochrome = false;
	requested.prism = false;
	return requested;
}

static bool switch_with_reload_answering(const Tileset_Settings &requested, bool reload_answer) {
	std::function<bool()> reload_tileset = [reload_answer]() { return reload_answer; };
	return switch_tileset_settings(requested, reload_tileset);
}

static void check_settings_are(const Tileset_Settings &expected) {
	Tileset_Settings actual = current_tileset_settings();
	CHECK_MESSAGE(actual.monochrome == expected.monochrome, "monochrome is ", actual.monochrome, ", expected ", expected.monochrome);
	CHECK_MESSAGE(actual.prism == expected.prism, "prism is ", actual.prism, ", expected ", expected.prism);
	CHECK_MESSAGE(actual.allow_256_tiles == expected.allow_256_tiles, "256 tiles is ", actual.allow_256_tiles, ", expected ", expected.allow_256_tiles);
}

static void check_canceled_switch_puts_back(const Tileset_Settings &initial, const Tileset_Settings &requested) {
	bool kept = switch_with_reload_answering(requested, RELOAD_CANCELED);
	CHECK_MESSAGE(kept == false, "a canceled switch reports it was kept");
	check_settings_are(initial);
}

TEST_CASE("a canceled switch to 256 tiles leaves the setting off" * doctest::should_fail()) {
	INFO("switch to 256 tiles");
	TilesetSettingsScope scope(CRYSTAL_WITHOUT_256_TILES);
	check_canceled_switch_puts_back(CRYSTAL_WITHOUT_256_TILES, requested_with_256_tiles(true));
}

TEST_CASE("a canceled switch off 256 tiles leaves the setting on" * doctest::should_fail()) {
	INFO("switch off 256 tiles");
	TilesetSettingsScope scope(CRYSTAL_WITH_256_TILES);
	check_canceled_switch_puts_back(CRYSTAL_WITH_256_TILES, requested_with_256_tiles(false));
}

TEST_CASE("a canceled switch to monochrome puts back crystal palettes" * doctest::should_fail()) {
	INFO("crystal to monochrome");
	TilesetSettingsScope scope(CRYSTAL_WITHOUT_256_TILES);
	check_canceled_switch_puts_back(CRYSTAL_WITHOUT_256_TILES, requested_monochrome());
}

TEST_CASE("a canceled switch to monochrome puts back prism" * doctest::should_fail()) {
	INFO("prism to monochrome");
	TilesetSettingsScope scope(PRISM_WITHOUT_256_TILES);
	check_canceled_switch_puts_back(PRISM_WITHOUT_256_TILES, requested_monochrome());
}

TEST_CASE("a canceled switch to prism puts back crystal palettes" * doctest::should_fail()) {
	INFO("crystal to prism");
	TilesetSettingsScope scope(CRYSTAL_WITHOUT_256_TILES);
	check_canceled_switch_puts_back(CRYSTAL_WITHOUT_256_TILES, requested_prism());
}

TEST_CASE("a canceled switch to prism puts back monochrome" * doctest::should_fail()) {
	INFO("monochrome to prism");
	TilesetSettingsScope scope(MONOCHROME_WITHOUT_256_TILES);
	check_canceled_switch_puts_back(MONOCHROME_WITHOUT_256_TILES, requested_prism());
}

TEST_CASE("a canceled switch to crystal palettes puts back monochrome" * doctest::should_fail()) {
	INFO("monochrome to crystal");
	TilesetSettingsScope scope(MONOCHROME_WITHOUT_256_TILES);
	check_canceled_switch_puts_back(MONOCHROME_WITHOUT_256_TILES, requested_crystal());
}

TEST_CASE("a canceled switch to crystal palettes puts back prism" * doctest::should_fail()) {
	INFO("prism to crystal");
	TilesetSettingsScope scope(PRISM_WITHOUT_256_TILES);
	check_canceled_switch_puts_back(PRISM_WITHOUT_256_TILES, requested_crystal());
}

TEST_CASE("a canceled palette switch leaves 256 tiles as it was" * doctest::should_fail()) {
	INFO("monochrome switch with 256 tiles on");
	TilesetSettingsScope scope(CRYSTAL_WITH_256_TILES);
	check_canceled_switch_puts_back(CRYSTAL_WITH_256_TILES, requested_monochrome());
}

TEST_CASE("a completed switch keeps each requested setting") {
	INFO("completed switches");
	TilesetSettingsScope scope(CRYSTAL_WITHOUT_256_TILES);

	switch_with_reload_answering(requested_with_256_tiles(true), RELOAD_COMPLETED);
	check_settings_are(CRYSTAL_WITH_256_TILES);

	switch_with_reload_answering(requested_with_256_tiles(false), RELOAD_COMPLETED);
	check_settings_are(CRYSTAL_WITHOUT_256_TILES);

	switch_with_reload_answering(requested_monochrome(), RELOAD_COMPLETED);
	check_settings_are(MONOCHROME_WITHOUT_256_TILES);

	switch_with_reload_answering(requested_prism(), RELOAD_COMPLETED);
	check_settings_are(PRISM_WITHOUT_256_TILES);

	switch_with_reload_answering(requested_crystal(), RELOAD_COMPLETED);
	check_settings_are(CRYSTAL_WITHOUT_256_TILES);
}

TEST_CASE("a completed switch to monochrome keeps 256 tiles as it was") {
	INFO("monochrome switch with 256 tiles on");
	TilesetSettingsScope scope(CRYSTAL_WITH_256_TILES);
	switch_with_reload_answering(requested_monochrome(), RELOAD_COMPLETED);
	check_settings_are(MONOCHROME_WITH_256_TILES);
}

TEST_CASE("the reload sees the requested settings") {
	INFO("settings seen by the reload");
	TilesetSettingsScope scope(CRYSTAL_WITHOUT_256_TILES);
	std::vector<Tileset_Settings> seen;
	std::function<bool()> reload_tileset = [&seen]() {
		seen.push_back(current_tileset_settings());
		return RELOAD_COMPLETED;
	};

	switch_tileset_settings(requested_with_256_tiles(true), reload_tileset);
	switch_tileset_settings(requested_monochrome(), reload_tileset);
	switch_tileset_settings(requested_prism(), reload_tileset);
	switch_tileset_settings(requested_crystal(), reload_tileset);

	REQUIRE_MESSAGE(seen.size() == 4, "the reload ran ", seen.size(), " times");
	CHECK_MESSAGE(seen[0].allow_256_tiles, "the reload did not see 256 tiles on");
	CHECK_MESSAGE((seen[1].monochrome && !seen[1].prism), "the reload did not see monochrome");
	CHECK_MESSAGE((seen[2].prism && !seen[2].monochrome), "the reload did not see prism");
	CHECK_MESSAGE((!seen[3].prism && !seen[3].monochrome), "the reload did not see crystal palettes");
}

TEST_CASE("the reload runs once for a completed and for a canceled switch") {
	INFO("reload count");
	TilesetSettingsScope scope(CRYSTAL_WITHOUT_256_TILES);
	int reload_count = 0;
	bool reload_answer = RELOAD_COMPLETED;
	std::function<bool()> reload_tileset = [&reload_count, &reload_answer]() {
		reload_count += 1;
		return reload_answer;
	};

	switch_tileset_settings(requested_monochrome(), reload_tileset);
	CHECK_MESSAGE(reload_count == 1, "a completed switch reloaded ", reload_count, " times");

	reload_count = 0;
	reload_answer = RELOAD_CANCELED;
	switch_tileset_settings(requested_prism(), reload_tileset);
	CHECK_MESSAGE(reload_count == 1, "a canceled switch reloaded ", reload_count, " times");
}

TEST_CASE("the answer says the switch was kept after a completed reload") {
	INFO("answer of a completed switch");
	TilesetSettingsScope scope(CRYSTAL_WITHOUT_256_TILES);
	bool kept = switch_with_reload_answering(requested_monochrome(), RELOAD_COMPLETED);
	CHECK_MESSAGE(kept, "a completed switch reports it was not kept");
}
