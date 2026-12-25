#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODWildcatPath
#define UT_CUSTOM_MOCK_ODWildcatLine
#define UT_CUSTOM_MOCK_ODWildcatNumber
#define UT_CUSTOM_MOCK_ODInitError
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fclose
#define UT_CUSTOM_MOCK_ferror
#define UT_CUSTOM_MOCK_free
static char path[20];
static int calls, errors, closes, opens, missing, short_at, freed, too_long;
static BOOL no_memory, local_rate, io_error;
static char graphics, reliable;
static const char *const names[] = {
   "SYSINFO.DAT",
#ifdef ODPLAT_NIX
   "sysinfo.dat",
#endif
   "USERINFO.DAT"
#ifdef ODPLAT_NIX
   , "userinfo.dat"
#endif
};
#define USER_INDEX (sizeof(names) / sizeof(names[0]) / 2)
static char *utm_ODWildcatPath(const char *name)
{
   UT_ASSERT(!utm_strcmp(name, names[opens]));
   return no_memory ? NULL : utm_strcpy(path, name);
}
FILE *utm_fopen(const char *name, const char *mode)
{
   UT_ASSERT(!utm_strcmp(name, names[opens]));
   UT_ASSERT(!utm_strcmp(mode, "rb"));
   return ++opens <= missing ? NULL : (FILE *)path;
}
int utm_fclose(FILE *file) { ++closes; return 0; }
int utm_ferror(FILE *file) { return io_error; }
void utm_free(void *p) { UT_ASSERT_EQ_PTR(path, p); ++freed; }
void utm_ODInitError(char *text)
{
   UT_ASSERT(!utm_strcmp(text, missing >= (int)USER_INDEX ?
      "Error:  Invalid format parsing USERINFO.DAT!" :
      "Error:  Invalid format parsing SYSINFO.DAT!"));
   ++errors;
}
static BOOL utm_ODWildcatLine(FILE *file, char *line, INT limit, BOOL copy)
{
   UT_ASSERT_EQ_INT(!calls && missing < (int)USER_INDEX ? 38 : 126, limit);
   UT_ASSERT(!copy);
   ++calls;
   utm_strcpy(line, calls == 15 ? "Alias" : "Station");
   if(calls == too_long) utm_strcpy(line, "123456789012345678901234567890123456");
   if(calls == 4) line[0] = graphics;
   if(calls == 5) line[0] = reliable;
   return calls != short_at;
}
static DWORD utm_ODWildcatNumber(const char *text)
{
   if(calls == 2) return local_rate ? 0 : 19200;
   return calls + 65536UL;
}
static void read_info(int skip, char mode)
{
   missing = skip;
   graphics = mode;
   calls = opens = closes = errors = freed = 0;
   memset(&odWildcat, 0, sizeof(odWildcat));
   memset(&od_control, 0, sizeof(od_control));
   od_control.user_timelimit = 41;
   od_control.user_ansi = TRUE;
   utt_ODReadWildcat();
   UT_ASSERT_EQ_INT(opens - closes, freed);
}
static void records(void)
{
   no_memory = TRUE;
   read_info(0, 'Y');
   UT_ASSERT(!opens);
   no_memory = FALSE;
   read_info(2 * USER_INDEX, 'Y');
   UT_ASSERT(!odWildcat.path && !closes && !errors);
   read_info(0, 'y');
   UT_ASSERT(opens == 1 && errors && closes && calls == 4 && !odWildcat.lines);
   UT_ASSERT(od_control.user_ansi && od_control.user_timelimit == 41);
   UT_ASSERT(!utm_strcmp(od_control.system_name, "Station") && od_control.baud == 19200);
   reliable = 'y';
   short_at = 18;
   read_info(0, 'N');
   UT_ASSERT(errors && closes && !odWildcat.lines && calls == 18);
   UT_ASSERT(!od_control.user_ansi && !od_control.user_rip && !od_control.user_error_free);
   UT_ASSERT(od_control.user_timelimit == 6 && od_control.user_msg_area == 11);
   UT_ASSERT(odWildcat.banked == 7 && odWildcat.menu == 12 && odWildcat.door == 13);
   reliable = 'Y';
   local_rate = TRUE;
   short_at = 19;
   read_info(USER_INDEX - 1, 'Y');
   UT_ASSERT(odWildcat.lines == 18 && !errors && calls == 19);
   UT_ASSERT(od_control.od_force_local && !od_control.baud);
   UT_ASSERT(od_control.user_ansi && !od_control.user_rip && od_control.user_error_free);
   io_error = TRUE;
   read_info(0, 'R');
   UT_ASSERT(!odWildcat.lines && errors);
   io_error = FALSE;
   short_at = 0;
   read_info(0, 'R');
   UT_ASSERT(od_control.user_ansi && od_control.user_rip);
   UT_ASSERT(odWildcat.lines == 19 && closes && !errors && calls == 19);
}
static void user_record(void)
{
   reliable = 'Y';
   read_info(USER_INDEX, 'R');
   UT_ASSERT(errors && !odWildcat.lines && calls == 4);
   too_long = 1;
   read_info(USER_INDEX, 'Y');
   UT_ASSERT(errors && !odWildcat.lines);
   too_long = 15;
   read_info(USER_INDEX, 'Y');
   UT_ASSERT(errors && !odWildcat.lines);
   too_long = 0;
   short_at = 18;
   read_info(USER_INDEX, 'N');
   UT_ASSERT(!odWildcat.lines && errors && !od_control.user_ansi);
   short_at = 0;
   read_info(2 * USER_INDEX - 1, 'Y');
   UT_ASSERT(odWildcat.userInfo && odWildcat.lines == 18 && calls == 18 && !errors);
   UT_ASSERT(!utm_strcmp(od_control.user_name, "Station") && !od_control.system_name[0]);
   UT_ASSERT(!utm_strcmp(od_control.user_handle, "Alias"));
   UT_ASSERT(od_control.user_timelimit == 8 && od_control.user_msg_area == 10);
   UT_ASSERT(od_control.user_downloads == 65553UL && od_control.user_downk == 65554UL);
}
static const UTTestCase ut_cases[] = {{"system record", records}, {"user record", user_record}};
