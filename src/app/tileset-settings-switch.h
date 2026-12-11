#ifndef TILESET_SETTINGS_SWITCH_H
#define TILESET_SETTINGS_SWITCH_H

#include <functional>

struct Tileset_Settings {
	bool monochrome;
	bool prism;
	bool allow_256_tiles;
};

Tileset_Settings current_tileset_settings(void);

bool switch_tileset_settings(const Tileset_Settings &requested, const std::function<bool()> &reload_tileset);

#endif
