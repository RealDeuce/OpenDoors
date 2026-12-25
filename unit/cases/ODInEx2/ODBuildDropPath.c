#include <limits.h>
#include <setjmp.h>
#define UT_CUSTOM_MOCK_strlen
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_exit
#define UT_CUSTOM_MOCK_ODInitError
#define UT_CUSTOM_MOCK_ODMakeFilename
static jmp_buf target;
static BOOL fail;
static char storage[200];
static unsigned errors;
size_t utm_strlen(const char *s) { return *s == 'x' ? INT_MAX : 90; }
void *utm_malloc(size_t n)
{
   UT_ASSERT_EQ_UINT(182, n);
   return fail ? NULL : storage;
}
void utm_exit(int status) { UT_ASSERT_EQ_INT(17, status); longjmp(target, 1); }
void utm_ODInitError(char *message) { UT_ASSERT_NOT_NULL(message); ++errors; }
tODResult utm_ODMakeFilename(char *out, const char *dir, const char *name, INT size)
{
   UT_ASSERT_EQ_PTR(storage, out);
   UT_ASSERT_EQ_UINT(182, size);
   UT_ASSERT(!strcmp(dir, "dir") && !strcmp(name, "name"));
   return kODRCSuccess;
}
static void paths(void)
{
   od_control.od_errorlevel[1] = 17;
   UT_ASSERT_EQ_PTR(storage, utt_ODBuildDropPath("dir", "name"));
   if(!setjmp(target)) { utt_ODBuildDropPath("x", "name"); UT_ASSERT(FALSE); }
   if(!setjmp(target)) { utt_ODBuildDropPath("dir", "x"); UT_ASSERT(FALSE); }
   fail = TRUE;
   if(!setjmp(target)) { utt_ODBuildDropPath("dir", "name"); UT_ASSERT(FALSE); }
   UT_ASSERT_EQ_UINT(3, errors);
}
static const UTTestCase ut_cases[] = {{"drop file path", paths}};
