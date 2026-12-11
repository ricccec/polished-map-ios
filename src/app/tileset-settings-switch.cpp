#include "tileset-settings-switch.h"
#include "config.h"

Tileset_Settings current_tileset_settings(void) {
	Tileset_Settings settings;
	settings.monochrome = Config::monochrome();
	settings.prism = Config::prism();
	settings.allow_256_tiles = Config::allow_256_tiles();
	return settings;
}

static void apply_tileset_settings(const Tileset_Settings &settings) {
	Config::monochrome(settings.monochrome);
	Config::prism(settings.prism);
	Config::allow_256_tiles(settings.allow_256_tiles);
}

bool switch_tileset_settings(const Tileset_Settings &requested, const std::function<bool()> &reload_tileset) {
	const Tileset_Settings previous = current_tileset_settings();
	apply_tileset_settings(requested);
	const bool reloaded = reload_tileset();
	if (!reloaded) { apply_tileset_settings(previous); }
	return reloaded;
}
