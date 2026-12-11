#ifndef MAP_CONSTANTS_H
#define MAP_CONSTANTS_H

#include <sstream>

enum class Map_Size_Field_Order { WIDTH_FIRST, HEIGHT_FIRST };

bool is_valid_map_size(int width, int height);

bool read_map_constant_size(std::istringstream &fields, Map_Size_Field_Order order, int &width, int &height);

#endif
