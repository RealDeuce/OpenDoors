#include "../ODLog/errno_mock.h"
#include "drop_strings.h"
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fclose
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_calloc
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_ODDropRead
#define UT_CUSTOM_MOCK_ODDropValidate
#define UT_CUSTOM_MOCK_ODDropApply
static tDoorDrop r;
static char key[65];
static unsigned fail_at, applied, closed, released;
#define UT_CUSTOM_MOCK_ferror
int utm_ferror(FILE *f) { return fail_at == 5; }
FILE *utm_fopen(const char *path, const char *mode)
{
   UT_ASSERT(utm_strcmp(mode, "rb") == 0);
   return fail_at == 3 ? NULL : (FILE *)&r;
}
int utm_fclose(FILE *file) { ++closed; return 0; }
void *utm_calloc(size_t n, size_t size)
{
   UT_ASSERT(n * size == sizeof(r));
   return fail_at == 4 ? NULL : &r;
}
void *utm_malloc(size_t size)
{
   UT_ASSERT(size == sizeof(key));
   return fail_at == 7 ? NULL : key;
}
void utm_free(void *ptr) { UT_ASSERT(ptr == NULL || ptr == &r); ++released; }
static BOOL utm_ODDropRead(FILE *file, tDoorDrop *p)
{
   utm_strcpy(p->value[Alias], "RealDeuce");
   utm_strcpy(p->value[Number], "2147483647");
   utm_strcpy(p->value[UserKey], "Mixed.Key");
   return fail_at != 5;
}
static BOOL utm_ODDropValidate(tDoorDrop *p) { return fail_at != 6; }
static void utm_ODDropApply(tDoorDrop *p) { ++applied; }
static void load(void)
{
   UT_ASSERT(!utt_ODInitReadDoorDrop(NULL, NULL));
   UT_ASSERT(!utt_ODInitReadDoorDrop("", NULL));
   for(fail_at = 3; fail_at <= 7; ++fail_at)
   {
      UT_ASSERT(!utt_ODInitReadDoorDrop("/node.ini", NULL));
      UT_ASSERT_EQ_UINT(0, applied);
   }
   UT_ASSERT(utt_ODInitReadDoorDrop("DOORDROP.INI", NULL));
   UT_ASSERT_EQ_UINT(1, applied);
   UT_ASSERT_EQ_UINT(5, closed);
   UT_ASSERT_EQ_UINT(5, released);
   UT_ASSERT(utm_strcmp(pszLauncherUserID, "Mixed.Key") == 0);
}
static void inspect(void)
{
   static tODLaunch launch;
   unsigned count = applied;
   fail_at = 3;
   ut_errno_value = ENOENT;
   UT_ASSERT(!utt_ODInitReadDoorDrop("path",&launch));
   UT_ASSERT_EQ_INT(OD_DROP_MISSING,launch.failure);
   ut_errno_value = EACCES;
   UT_ASSERT(!utt_ODInitReadDoorDrop("path",&launch));
   UT_ASSERT_EQ_INT(OD_DROP_IO,launch.failure);
   fail_at = 5;
   UT_ASSERT(!utt_ODInitReadDoorDrop("path",&launch));
   UT_ASSERT_EQ_INT(OD_DROP_IO,launch.failure);
   fail_at = 6;
   UT_ASSERT(!utt_ODInitReadDoorDrop("path", &launch));
   UT_ASSERT_EQ_INT(OD_DROP_INVALID,launch.failure);
   fail_at = 0;
   UT_ASSERT(utt_ODInitReadDoorDrop("path", &launch));
   UT_ASSERT_EQ_UINT(count, applied);
   UT_ASSERT_EQ_PTR(&r, launch.storage);
   UT_ASSERT(utm_strcmp("RealDeuce", launch.info.alias) == 0);
   UT_ASSERT(utm_strcmp("2147483647", launch.info.number) == 0);
   UT_ASSERT(utm_strcmp("Mixed.Key", launch.info.id) == 0);
   fail_at = 3;
   UT_ASSERT(utt_ODInitReadDoorDrop(NULL, &launch));
   UT_ASSERT_EQ_UINT(count + 1, applied);
}
static const UTTestCase ut_cases[] = {{"launcher ownership", load}, {"inspect", inspect}};
