#include "map-constants.h"

static constexpr int MIN_MAP_SIDE = 1;
static constexpr int MAX_MAP_SIDE = 255;

static bool is_valid_map_side(int side) {
	return MIN_MAP_SIDE <= side && side <= MAX_MAP_SIDE;
}

bool is_valid_map_size(int width, int height) {
	return is_valid_map_side(width) && is_valid_map_side(height);
}

bool read_map_constant_size(std::istringstream &fields, Map_Size_Field_Order order, int &width, int &height) {
	char comma;
	if (order == Map_Size_Field_Order::WIDTH_FIRST) {
		fields >> width >> comma >> height;
	}
	else {
		fields >> height >> comma >> width;
	}
	if (fields.fail()) {
		return false;
	}
	return is_valid_map_size(width, height);
}
