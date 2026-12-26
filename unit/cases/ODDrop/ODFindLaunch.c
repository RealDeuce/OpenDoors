#define utm_strlen length_of
#include "drop_strings.h"
#undef utm_strlen
size_t utm_strlen(const char *s) { return *s == '!' ? INT_MAX : length_of(s); }
#define UT_CUSTOM_MOCK_ODDirOpen
#define UT_CUSTOM_MOCK_ODDirRead
#define UT_CUSTOM_MOCK_ODDirClose
#define UT_CUSTOM_MOCK_ODLaunchMatch
static BOOL utm_ODLaunchMatch(INT type, INT expected)
{
   return expected == NO_DOOR_FILE || expected == type || (expected == DOORSYS_DRWY && type == DOORSYS_GAP);
}
#define UT_CUSTOM_MOCK_ODLaunchType
#define UT_CUSTOM_MOCK_ODMakeFilename
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_free
static int fail, closed, reads, released;
static const char *entries[5];
static char out[64];
static int token;
void *utm_malloc(size_t n) { UT_ASSERT(n <= sizeof(out)); return fail == 2 ? NULL : out; }
void utm_free(void *p) { UT_ASSERT_EQ_PTR(p,out); ++released; }
tODResult utm_ODDirOpen(const char *path, WORD a, tODDirHandle *d)
{
   UT_ASSERT(strstr(path,"*.*") != NULL);
   *d = ODPTR2HANDLE(&token, int);
   reads = 0;
   return fail == 3 ? kODRCNoMatch : kODRCSuccess;
}
tODResult utm_ODDirRead(tODDirHandle d, tODDirEntry *e)
{
   if(!entries[reads]) return fail == 4 ? kODRCGeneralFailure : kODRCEndOfFile;
   utm_strcpy(e->szFileName, entries[reads++]);
   return kODRCSuccess;
}
void utm_ODDirClose(tODDirHandle d) { ++closed; }
tODResult utm_ODMakeFilename(char *o, const char *dir, const char *base, INT n)
{
   utm_strcpy(o, dir);
   utm_strcpy(o+utm_strlen(o),"/");
   utm_strcpy(o+utm_strlen(o),base);
   return fail == 5 ? kODRCFilenameTooLong : kODRCSuccess;
}
static INT utm_ODLaunchType(const char *s)
{
   if(*s == 'c') return DOORSYS_GAP;
   return *s == 'a' ? BBSDEVDRP : *s == 'b' ? DOOR32SYS : NO_DOOR_FILE;
}
static void search(void)
{
   tODCaller r;
   UT_ASSERT(utt_ODFindLaunch("!", NO_DOOR_FILE, &r));
   UT_ASSERT(utt_ODFindLaunch("dir", NO_DOOR_FILE, &r));
   entries[0] = "ignore";
   entries[1] = "a";
   entries[2] = "b";
   UT_ASSERT(utt_ODFindLaunch("dir", NO_DOOR_FILE, &r));
   entries[3] = "b";
   UT_ASSERT(utt_ODFindLaunch("dir", DOOR32SYS, &r));
   entries[3] = NULL;
   UT_ASSERT(!utt_ODFindLaunch("dir", DOOR32SYS, &r));
   UT_ASSERT_EQ_INT(DOOR32SYS, r.format);
   UT_ASSERT(utm_strcmp(r.path, "dir/b") == 0);
   entries[2] = NULL;
   UT_ASSERT(!utt_ODFindLaunch("d[?]*\\", NO_DOOR_FILE, &r));
   UT_ASSERT_EQ_INT(BBSDEVDRP, r.format);
   UT_ASSERT_EQ_INT(5, closed);
   for(fail = 2; fail <= 5; ++fail)
      UT_ASSERT(utt_ODFindLaunch("dir", NO_DOOR_FILE, &r));
   UT_ASSERT_EQ_INT(6, released);
   fail = 0;
   entries[0] = "c";
   UT_ASSERT(!utt_ODFindLaunch("dir", DOORSYS_DRWY, &r));
}
static const UTTestCase ut_cases[] = {{"unambiguous directory", search}};
