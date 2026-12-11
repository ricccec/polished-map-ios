#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#ifdef __APPLE__
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <unistd.h>

#include <cstdlib>
#include <vector>
#endif

static const char *const ASAN_OPTIONS_WITHOUT_CONTAINER_OVERFLOW = "detect_container_overflow=0";

extern "C" const char *__asan_default_options() {
	return ASAN_OPTIONS_WITHOUT_CONTAINER_OVERFLOW;
}

#ifdef __APPLE__
static const char *const OBJC_FORK_SAFETY_VARIABLE = "OBJC_DISABLE_INITIALIZE_FORK_SAFETY";
static const char *const OBJC_FORK_SAFETY_DISABLED = "YES";

// The Objective-C runtime reads the variable when the process starts, and a forked test child that
// touches a class not yet initialised in its parent is killed unless it is set.
__attribute__((constructor)) static void restart_with_objc_fork_safety_disabled() {
	if (getenv(OBJC_FORK_SAFETY_VARIABLE)) { return; }
	setenv(OBJC_FORK_SAFETY_VARIABLE, OBJC_FORK_SAFETY_DISABLED, 1);
	uint32_t path_size = 0;
	_NSGetExecutablePath(NULL, &path_size);
	std::vector<char> path(path_size);
	if (_NSGetExecutablePath(path.data(), &path_size) != 0) { return; }
	execv(path.data(), *_NSGetArgv());
}
#endif
