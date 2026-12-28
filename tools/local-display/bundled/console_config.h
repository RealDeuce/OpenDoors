#ifndef ST_CONSOLE_CONFIG_H_
#define ST_CONSOLE_CONFIG_H_
/* In-process backends for the bundled bindings. All other optional
 * backends and direct library bindings are disabled. */
#include "st_console_test_config.h"
#ifdef _WIN32
#define ST_CONSOLE_HAVE_GDI 1
#define ST_CONSOLE_HAVE_WIN32 1
#elif !defined(__APPLE__)
#define ST_CONSOLE_HAVE_X11 1
#endif
#endif
