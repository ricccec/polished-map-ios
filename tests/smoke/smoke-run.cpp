// Loads the example/ project through the model the way the app opens a map, prints one line of
// numbers per scenario, and compares them with the recorded run in tests/smoke/last-run.txt.
// The run fails without a recorded run; pass --accept to record the current numbers.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#pragma warning(push, 0)
#include <FL/filename.H>
#pragma warning(pop)

#include "config.h"
#include "map.h"
#include "metatileset.h"

namespace {

const std::string EXAMPLE_PROJECT = std::string(PROJECT_ROOT) + "/example/";
const std::string RECORDED_RUN_PATH = std::string(PROJECT_ROOT) + "/tests/smoke/last-run.txt";
const Palettes SMOKE_PALETTES = Palettes::DAY;

const int EXIT_CHANGED = 1;
const int EXIT_NO_RECORDED_RUN = 2;

const uint64_t FNV_OFFSET_BASIS = 1469598103934665603ULL;
const uint64_t FNV_PRIME = 1099511628211ULL;

struct Map_Scenario {
	std::string blk_name;
	uint8_t width, height;
	std::string tileset_name;
};

const std::vector<std::string> TILESET_SCENARIOS = {"johto", "johto_modern", "kanto"};

const std::vector<Map_Scenario> MAP_SCENARIOS = {
	{"Johto.235x135.johto.blk", 235, 135, "johto"},
	{"Kanto.180x135.kanto.blk", 180, 135, "kanto"},
};

uint64_t hash_bytes(const uchar *bytes, size_t length) {
	uint64_t hash = FNV_OFFSET_BASIS;
	for (size_t i = 0; i < length; i++) {
		hash ^= bytes[i];
		hash *= FNV_PRIME;
	}
	return hash;
}

std::string format_hash(uint64_t hash) {
	char text[17] = {};
	snprintf(text, sizeof(text), "%016llx", (unsigned long long)hash);
	return text;
}

std::string load_metatileset(Metatileset &metatileset, const std::string &tileset_name) {
	char path[FL_PATH_MAX] = {};
	const char *root = EXAMPLE_PROJECT.c_str();
	Tileset &tileset = metatileset.tileset();
	tileset.name(tileset_name.c_str());

	Config::palette_map_path(path, root, tileset_name.c_str());
	Palette_Map::Result palette_result = tileset.read_palette_map(path);
	if (palette_result != Palette_Map::Result::PALETTE_OK) { return "palette map failed"; }

	Config::tileset_path(path, root, tileset_name.c_str());
	Tileset::Result graphics_result = tileset.read_graphics(path, NULL, NULL, SMOKE_PALETTES);
	if (graphics_result != Tileset::Result::GFX_OK) { return Tileset::error_message(graphics_result); }

	Config::metatileset_path(path, root, tileset_name.c_str());
	Metatileset::Result metatile_result = metatileset.read_metatiles(path);
	if (metatile_result != Metatileset::Result::META_OK) { return Metatileset::error_message(metatile_result); }
	return "";
}

std::string run_tileset_scenario(const std::string &tileset_name) {
	Metatileset metatileset;
	std::string failure = load_metatileset(metatileset, tileset_name);
	std::ostringstream line;
	line << "tileset " << tileset_name << ": ";
	if (!failure.empty()) {
		line << "FAILED " << failure;
		return line.str();
	}
	const Tileset &tileset = metatileset.const_tileset();
	line << "tiles=" << tileset.num_tiles() << " metatiles=" << metatileset.size();
	return line.str();
}

std::string run_map_scenario(const Map_Scenario &scenario) {
	Metatileset metatileset;
	std::string failure = load_metatileset(metatileset, scenario.tileset_name);
	std::ostringstream line;
	line << "map " << scenario.blk_name << ": ";
	if (!failure.empty()) {
		line << "FAILED " << failure;
		return line.str();
	}
	Map map;
	map.size(scenario.width, scenario.height);
	std::string blk_path = EXAMPLE_PROJECT + "maps/" + scenario.blk_name;
	Map::Result map_result = map.read_blocks(blk_path.c_str());
	if (map_result != Map::Result::MAP_OK) {
		line << "FAILED " << Map::error_message(map_result);
		return line.str();
	}
	uchar *rgb = metatileset.print_rgb(map);
	size_t rgb_length = (size_t)map.width() * METATILE_PX_SIZE * map.height() * METATILE_PX_SIZE * NUM_CHANNELS;
	uint64_t rgb_hash = hash_bytes(rgb, rgb_length);
	delete [] rgb;
	line << "blocks=" << map.size() << " rgb_bytes=" << rgb_length << " rgb_hash=" << format_hash(rgb_hash);
	return line.str();
}

std::vector<std::string> run_all_scenarios() {
	std::vector<std::string> lines;
	for (const std::string &tileset_name : TILESET_SCENARIOS) {
		lines.push_back(run_tileset_scenario(tileset_name));
	}
	for (const Map_Scenario &scenario : MAP_SCENARIOS) {
		lines.push_back(run_map_scenario(scenario));
	}
	return lines;
}

std::vector<std::string> read_recorded_run() {
	std::vector<std::string> lines;
	std::ifstream file(RECORDED_RUN_PATH);
	std::string line;
	while (std::getline(file, line)) { lines.push_back(line); }
	return lines;
}

void write_recorded_run(const std::vector<std::string> &lines) {
	std::ofstream file(RECORDED_RUN_PATH);
	for (const std::string &line : lines) { file << line << '\n'; }
}

int count_changed_lines(const std::vector<std::string> &current, const std::vector<std::string> &recorded) {
	int changed = 0;
	size_t count = std::max(current.size(), recorded.size());
	for (size_t i = 0; i < count; i++) {
		std::string now = i < current.size() ? current[i] : "(missing)";
		std::string before = i < recorded.size() ? recorded[i] : "(missing)";
		if (now == before) {
			std::cout << "  same     " << now << '\n';
			continue;
		}
		std::cout << "  CHANGED  " << now << "\n           was " << before << '\n';
		changed++;
	}
	return changed;
}

void report_missing_recorded_run() {
	std::cout << "smoke: no recorded run in " << RECORDED_RUN_PATH << "; record one with: make smoke ACCEPT=1\n";
}

}

int main(int argc, char **argv) {
	bool accept = argc > 1 && std::string(argv[1]) == "--accept";
	std::vector<std::string> current = run_all_scenarios();
	std::vector<std::string> recorded = read_recorded_run();
	if (accept) {
		write_recorded_run(current);
		for (const std::string &line : current) { std::cout << "  recorded " << line << '\n'; }
		std::cout << "smoke: " << current.size() << " scenarios recorded\n";
		return 0;
	}
	if (recorded.empty()) {
		report_missing_recorded_run();
		return EXIT_NO_RECORDED_RUN;
	}
	int changed = count_changed_lines(current, recorded);
	std::cout << "smoke: " << current.size() << " scenarios, " << changed << " changed since the recorded run\n";
	return changed == 0 ? 0 : EXIT_CHANGED;
}
