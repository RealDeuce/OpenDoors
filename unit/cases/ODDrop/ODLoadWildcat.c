#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODWildcatPath
#define UT_CUSTOM_MOCK_ODWildcatLine
#define UT_CUSTOM_MOCK_ODWildcatNumber
static INT reason;
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fclose
#define UT_CUSTOM_MOCK_ferror
#define UT_CUSTOM_MOCK_free
static char path[20];
static int calls, errors, closes, opens, missing, short_at, freed, too_long;
#define UT_CUSTOM_MOCK_ODHostRead
#define UT_CUSTOM_MOCK_malloc
static tODControl stage, fixture;
static tODWildcat wc;
static tODHostImage image;
static int failure;
#define UT_CUSTOM_MOCK_ODParseOpenHandle
BOOL utm_ODParseOpenHandle(const char *s,DWORD_PTR *n)
{
   if(failure == 6 && calls == 2) return FALSE;
   if(failure == 7 && calls != 2) return FALSE;
   *n = failure == 9 ? 2147483648UL : failure == 8 ? 32768UL : calls == 2 ? 19200UL : (unsigned)calls;
   return TRUE;
}
void *utm_malloc(size_t size) { return failure==1 ? NULL : &stage; }

#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_strcasecmp
#define utm_stricmp utm_strcasecmp
#endif
#define UT_CUSTOM_MOCK_stricmp
int utm_stricmp(const char *a,const char *b) { return failure==3 || utm_strcmp(a,b); }
static BOOL no_memory, local_rate, io_error;
static char graphics, reliable;
static const char *const names[] = {
   "SYSINFO.DAT",
   "USERINFO.DAT"
};
#define USER_INDEX (sizeof(names) / sizeof(names[0]) / 2)
#include "../ODLog/errno_mock.h"
BOOL utm_ODHostRead(FILE *f,tODHostImage *h)
{ if(failure==2) ut_errno_value=EIO; return failure!=2; }
#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_ODExitCompanion
BOOL utm_ODExitCompanion(char *p,const char *n)
{
   ut_errno_value = failure==4 ? EEXIST : failure==10 ? EACCES : 0;
   if(opens < missing || failure==4 || failure==10) { ++opens; return FALSE; }
   return TRUE;
}
#endif
static char *utm_ODWildcatPath(const char *primary,const char *name)
{
   UT_ASSERT(!utm_strcmp(primary,"door.sys"));
   UT_ASSERT(!utm_strcmp(name, names[opens]));
   return no_memory ? NULL : utm_strcpy(path, name);
}
FILE *utm_fopen(const char *name, const char *mode)
{
   UT_ASSERT(!utm_strcmp(name, names[opens]));
   UT_ASSERT(!utm_strcmp(mode, "rb"));
   ut_errno_value = failure==5 ? EACCES : ENOENT;
   return ++opens <= missing || failure==5 ? NULL : (FILE *)path;
}
int utm_fclose(FILE *file) { ++closes; return 0; }
int utm_ferror(FILE *file) { return io_error; }
void utm_free(void *p) { if(p && p != &stage) { UT_ASSERT_EQ_PTR(path, p); ++freed; } }
static BOOL utm_ODWildcatLine(FILE *file, char *line, INT limit, BOOL copy)
{
   UT_ASSERT_EQ_INT(!calls && missing < (int)USER_INDEX ? 38 : 126, limit);
   UT_ASSERT(!copy);
   ++calls;
   utm_strcpy(line, calls == 15 ? "Alias" : "Station");
   if(calls == too_long) utm_strcpy(line, "123456789012345678901234567890123456");
   if(calls == 2) utm_strcpy(line, local_rate ? "LOCAL" : " 019200 ");
   if(calls == 6 && failure==7) line[0]=0;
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
   memset(&wc, 0, sizeof(wc));
   memset(&fixture, 0, sizeof(fixture));
   utm_strcpy(fixture.user_name,"Station");
   fixture.user_timelimit = 41;
   fixture.user_ansi = TRUE;
   errors = utt_ODLoadWildcat("door.sys",fixture.user_name,&wc,&image,&fixture,&reason);
   UT_ASSERT_EQ_INT(opens - closes, freed);
}
static void records(void)
{
#ifdef ODPLAT_NIX
   failure=4;
   UT_ASSERT_EQ_INT(OD_DROP_AMBIGUOUS,utt_ODLoadWildcat("door.sys","X",&wc,&image,NULL,&reason));
   UT_ASSERT_EQ_INT(EEXIST,reason);
   failure=10; opens=0;
   UT_ASSERT_EQ_INT(OD_DROP_IO,utt_ODLoadWildcat("door.sys","X",&wc,&image,NULL,&reason));
   UT_ASSERT_EQ_INT(EACCES,reason);
   opens=0;
#endif
   failure=5;
   UT_ASSERT_EQ_INT(OD_DROP_IO,utt_ODLoadWildcat("door.sys","X",&wc,&image,NULL,&reason));
   UT_ASSERT_EQ_INT(EACCES,reason);
   failure=0;
   calls=opens=missing=0;
   graphics='Y';
   UT_ASSERT_EQ_INT(OD_DROP_OK,utt_ODLoadWildcat("door.sys","Station",&wc,&image,NULL,&reason));
   no_memory = TRUE;
   read_info(0, 'Y');
   UT_ASSERT(!opens);
   no_memory = FALSE;
   read_info(2 * USER_INDEX, 'Y');
   UT_ASSERT(!wc.path && !closes && !errors);
   for(failure=6;failure<=9;++failure)
   {
      read_info(0,'Y');
      UT_ASSERT(errors && !wc.lines && fixture.user_timelimit == 41);
   }
   failure=0;
   read_info(0, 'y');
   UT_ASSERT(opens == 1 && errors && closes && calls == 4 && !wc.lines);
   UT_ASSERT(fixture.user_ansi && fixture.user_timelimit == 41);
   UT_ASSERT(!fixture.system_name[0] && !fixture.baud);
   reliable = 'y';
   short_at = 18;
   read_info(0, 'N');
   UT_ASSERT(errors && closes && !wc.lines && calls == 18);
   UT_ASSERT(fixture.user_ansi && !fixture.user_rip && !fixture.user_error_free);
   UT_ASSERT(fixture.user_timelimit == 41 && !fixture.user_msg_area);
   UT_ASSERT(wc.banked == 7 && wc.menu == 12 && wc.door == 13);
   reliable = 'Y';
   local_rate = TRUE;
   short_at = 19;
   read_info(USER_INDEX - 1, 'Y');
   UT_ASSERT(wc.lines == 18 && !errors && calls == 19);
   UT_ASSERT(fixture.od_force_local && !fixture.baud);
   UT_ASSERT(fixture.user_ansi && !fixture.user_rip && fixture.user_error_free);
   io_error = TRUE;
   read_info(0, 'R');
   UT_ASSERT(!wc.lines && errors);
   io_error = FALSE;
   short_at = 0;
   read_info(0, 'R');
   UT_ASSERT(fixture.user_ansi && fixture.user_rip);
   UT_ASSERT(wc.lines == 19 && closes && !errors && calls == 19);
}
static void user_record(void)
{
   reliable = 'Y';
   for(failure=1;failure<=3;++failure)
   {
      read_info(USER_INDEX,'Y');
      UT_ASSERT(errors && !wc.lines);
   }
   failure=0;
   read_info(USER_INDEX, 'R');
   UT_ASSERT(errors && !wc.lines && calls == 4);
   too_long = 1;
   read_info(USER_INDEX, 'Y');
   UT_ASSERT(errors && !wc.lines);
   too_long = 15;
   read_info(USER_INDEX, 'Y');
   UT_ASSERT(errors && !wc.lines);
   too_long = 0;
   short_at = 18;
   read_info(USER_INDEX, 'N');
   UT_ASSERT(!wc.lines && errors && fixture.user_ansi);
   short_at = 0;
   read_info(2 * USER_INDEX - 1, 'Y');
   UT_ASSERT(wc.userInfo && wc.lines == 18 && calls == 18 && !errors);
   UT_ASSERT(!utm_strcmp(fixture.user_name, "Station") && !fixture.system_name[0]);
   UT_ASSERT(!utm_strcmp(fixture.user_handle, "Alias"));
   UT_ASSERT(fixture.user_timelimit == 8 && fixture.user_msg_area == 10);
   UT_ASSERT(fixture.user_downloads == 65553UL && fixture.user_downk == 65554UL);
}
static const UTTestCase ut_cases[] = {{"system record", records}, {"user record", user_record}};
