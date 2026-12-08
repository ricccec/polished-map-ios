#include "source-tree.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

static const char *const SOURCE_EXTENSIONS[] = {".cpp", ".h"};
static const char *const NON_FUNCTION_KEYWORDS[] = {"class", "struct", "enum", "union", "namespace", "extern"};
static const char *const TRAILING_QUALIFIERS[] = {"const", "override", "noexcept", "final"};

static bool has_source_extension(const fs::path &path) {
	std::string extension = path.extension().string();
	return std::find(std::begin(SOURCE_EXTENSIONS), std::end(SOURCE_EXTENSIONS), extension) != std::end(SOURCE_EXTENSIONS);
}

static std::vector<std::string> read_lines_without_carriage_returns(const fs::path &path) {
	std::ifstream stream(path);
	std::vector<std::string> lines;
	std::string line;
	while (std::getline(stream, line)) {
		if (!line.empty() && line.back() == '\r') { line.pop_back(); }
		lines.push_back(line);
	}
	return lines;
}

std::vector<Source_File> read_source_tree() {
	fs::path root(SOURCE_ROOT);
	std::vector<Source_File> files;
	for (const fs::directory_entry &entry : fs::recursive_directory_iterator(root)) {
		if (!entry.is_regular_file() || !has_source_extension(entry.path())) { continue; }
		fs::path relative = fs::relative(entry.path(), root);
		Source_File file;
		file.relative_path = relative.generic_string();
		file.folder = std::distance(relative.begin(), relative.end()) > 1 ? relative.begin()->string() : "";
		file.lines = read_lines_without_carriage_returns(entry.path());
		files.push_back(file);
	}
	std::sort(files.begin(), files.end(), [](const Source_File &a, const Source_File &b) {
		return a.relative_path < b.relative_path;
	});
	return files;
}

// Blanks comments and string/char literals so braces inside them are not counted.
class Code_Stripper {
public:
	std::string strip_line(const std::string &line) {
		std::string code;
		for (size_t i = 0; i < line.size(); i++) {
			char c = line[i], next = i + 1 < line.size() ? line[i + 1] : '\0';
			if (_in_block_comment) {
				if (c == '*' && next == '/') { _in_block_comment = false; i++; }
				continue;
			}
			if (c == '/' && next == '/') { break; }
			if (c == '/' && next == '*') { _in_block_comment = true; i++; continue; }
			if (c == '"' || c == '\'') { i = index_after_literal(line, i); code += ' '; continue; }
			code += c;
		}
		return code;
	}
private:
	bool _in_block_comment = false;

	static size_t index_after_literal(const std::string &line, size_t opening) {
		char quote = line[opening];
		for (size_t i = opening + 1; i < line.size(); i++) {
			if (line[i] == '\\') { i++; continue; }
			if (line[i] == quote) { return i; }
		}
		return line.size();
	}
};

// Follows only the first branch of each #if, so braces split across #else stay balanced.
class Preprocessor_Filter {
public:
	bool is_compiled_code(const std::string &code) {
		if (_in_macro_continuation) {
			_in_macro_continuation = ends_with_backslash(code);
			return false;
		}
		size_t first = code.find_first_not_of(" \t");
		if (first == std::string::npos || code[first] != '#') { return !inside_alternative_branch(); }
		track_directive(code.substr(first + 1));
		_in_macro_continuation = ends_with_backslash(code);
		return false;
	}
private:
	std::vector<bool> _alternative_branch_stack;
	bool _in_macro_continuation = false;

	static bool ends_with_backslash(const std::string &code) {
		size_t last = code.find_last_not_of(" \t");
		return last != std::string::npos && code[last] == '\\';
	}

	bool inside_alternative_branch() const {
		return std::find(_alternative_branch_stack.begin(), _alternative_branch_stack.end(), true) != _alternative_branch_stack.end();
	}

	void track_directive(const std::string &directive) {
		std::string keyword = directive.substr(directive.find_first_not_of(" \t") == std::string::npos ? 0 : directive.find_first_not_of(" \t"));
		if (keyword.rfind("if", 0) == 0) { _alternative_branch_stack.push_back(false); }
		else if ((keyword.rfind("el", 0) == 0) && !_alternative_branch_stack.empty()) { _alternative_branch_stack.back() = true; }
		else if (keyword.rfind("endif", 0) == 0 && !_alternative_branch_stack.empty()) { _alternative_branch_stack.pop_back(); }
	}
};

static bool is_identifier_char(char c) {
	return isalnum((unsigned char)c) || c == '_' || c == ':' || c == '~';
}

static bool contains_word(const std::string &text, const std::string &word) {
	for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1)) {
		bool starts_word = at == 0 || !is_identifier_char(text[at - 1]);
		bool ends_word = at + word.size() >= text.size() || !is_identifier_char(text[at + word.size()]);
		if (starts_word && ends_word) { return true; }
	}
	return false;
}

static std::string without_trailing_qualifiers(std::string header) {
	bool removed = true;
	while (removed) {
		removed = false;
		size_t last = header.find_last_not_of(" \t");
		header.erase(last == std::string::npos ? 0 : last + 1);
		for (const char *qualifier : TRAILING_QUALIFIERS) {
			std::string word(qualifier);
			if (header.size() >= word.size() && header.compare(header.size() - word.size(), word.size(), word) == 0) {
				header.erase(header.size() - word.size());
				removed = true;
			}
		}
	}
	return header;
}

static bool is_function_header(const std::string &header) {
	size_t open_paren = header.find('(');
	if (open_paren == std::string::npos) { return false; }
	if (header.substr(0, open_paren).find('=') != std::string::npos) { return false; }
	for (const char *keyword : NON_FUNCTION_KEYWORDS) {
		if (contains_word(header.substr(0, open_paren), keyword)) { return false; }
	}
	std::string trimmed = without_trailing_qualifiers(header);
	return !trimmed.empty() && trimmed.back() == ')';
}

static std::string function_name_in_header(const std::string &header) {
	size_t open_paren = header.find('(');
	size_t end = header.find_last_not_of(" \t", open_paren - 1) + 1;
	size_t start = end;
	while (start > 0 && is_identifier_char(header[start - 1])) { start--; }
	return header.substr(start, end - start);
}

struct Open_Brace {
	bool opens_function;
	size_t function_index;
	int depth_in_function;
};

std::vector<Function_Extent> find_function_extents(const Source_File &file) {
	Code_Stripper stripper;
	Preprocessor_Filter preprocessor;
	std::vector<Function_Extent> functions;
	std::vector<Open_Brace> open_braces;
	std::string pending_header;
	for (size_t line_index = 0; line_index < file.lines.size(); line_index++) {
		std::string code = stripper.strip_line(file.lines[line_index]);
		if (!preprocessor.is_compiled_code(code)) { continue; }
		int line_number = (int)line_index + 1;
		for (char c : code) {
			bool inside_function = !open_braces.empty() && open_braces.back().depth_in_function >= 0;
			if (c == '{') {
				if (inside_function) {
					Open_Brace parent = open_braces.back();
					int depth = parent.depth_in_function + 1;
					Function_Extent &function = functions[parent.function_index];
					function.max_nesting = std::max(function.max_nesting, depth);
					open_braces.push_back({false, parent.function_index, depth});
				}
				else if (is_function_header(pending_header)) {
					functions.push_back({function_name_in_header(pending_header), line_number, 0, 0});
					open_braces.push_back({true, functions.size() - 1, 0});
				}
				else {
					open_braces.push_back({false, 0, -1});
				}
				pending_header.clear();
			}
			else if (c == '}') {
				if (!open_braces.empty()) {
					Open_Brace closed = open_braces.back();
					open_braces.pop_back();
					if (closed.opens_function) {
						Function_Extent &function = functions[closed.function_index];
						function.line_count = line_number - function.first_line + 1;
					}
				}
				pending_header.clear();
			}
			else if (c == ';' || (c == ':' && pending_header.empty())) {
				pending_header.clear();
			}
			else {
				pending_header += c;
			}
		}
		pending_header += ' ';
	}
	return functions;
}
