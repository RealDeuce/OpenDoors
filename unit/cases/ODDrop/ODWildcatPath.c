#include "drop_strings.h"
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_memcpy
static char storage[180];
static BOOL fail;
void *utm_malloc(size_t n)
{
   UT_ASSERT(n < sizeof(storage));
   if(!fail) storage[n] = 42;
   return fail ? NULL : storage;
}
void *utm_memcpy(void *out, const void *in, size_t n)
{
   char *to = (char *)out;
   const char *from = (const char *)in;
   while(n--) *to++ = *from++;
   return out;
}
static void paths(void)
{
   char *szDropFilePath = "door.sys";
   UT_ASSERT(!utm_strcmp(utt_ODWildcatPath(szDropFilePath,"SYSINFO.DAT"), "SYSINFO.DAT"));
   szDropFilePath = "sub/node/door.sys";
   UT_ASSERT(!utm_strcmp(utt_ODWildcatPath(szDropFilePath,"SYSINFO.NEW"), "sub/node/SYSINFO.NEW"));
   UT_ASSERT(!utm_strcmp(utt_ODWildcatPath(szDropFilePath,"USERINFO.DAT"), "sub/node/USERINFO.DAT"));
   UT_ASSERT_EQ_INT(42, storage[sizeof("sub/node/USERINFO.DAT")]);
#ifndef ODPLAT_NIX
   szDropFilePath = "D:\\node\\door.sys";
   UT_ASSERT(!utm_strcmp(utt_ODWildcatPath(szDropFilePath,"SYSINFO.DAT"), "D:\\node\\SYSINFO.DAT"));
   szDropFilePath = "D:door.sys";
   UT_ASSERT(!utm_strcmp(utt_ODWildcatPath(szDropFilePath,"SYSINFO.NEW"), "D:SYSINFO.NEW"));
#endif
   fail = TRUE;
   UT_ASSERT_NULL(utt_ODWildcatPath(szDropFilePath,"SYSINFO.DAT"));
}
static const UTTestCase ut_cases[] = {{"beside selected file", paths}};
