#ifndef SOURCE_TREE_H
#define SOURCE_TREE_H

#include <string>
#include <vector>

struct Source_File {
	std::string relative_path; // e.g. "model/map.cpp", relative to src/
	std::string folder;        // first path component, or "" for a file directly in src/
	std::vector<std::string> lines;
};

struct Function_Extent {
	std::string name;   // qualified as written, e.g. "Main_Window::open_map"
	int first_line;     // 1-based line of the opening brace
	int line_count;     // opening brace to closing brace, inclusive
	int max_nesting;    // deepest block nested inside the body
};

std::vector<Source_File> read_source_tree();
std::vector<Function_Extent> find_function_extents(const Source_File &file);

#endif
