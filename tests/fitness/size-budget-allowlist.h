#ifndef SIZE_BUDGET_ALLOWLIST_H
#define SIZE_BUDGET_ALLOWLIST_H

#include <map>
#include <string>

constexpr int FILE_LINE_LIMIT = 250;
constexpr int FUNCTION_LINE_LIMIT = 50;

// Sizes over the limit on the day the budget started. Lower an entry when it shrinks; remove it
// when it drops under the limit. Never raise one.
extern const std::map<std::string, int> FILES_OVER_BUDGET;
extern const std::map<std::string, int> FUNCTIONS_OVER_BUDGET;

#endif
