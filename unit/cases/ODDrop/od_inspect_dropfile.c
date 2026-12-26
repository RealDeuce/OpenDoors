#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODFindLaunch
static const char *utm_ODFindLaunch(const char *dir, INT requested, tODCaller *info)
{
   if(requested == NO_DOOR_FILE) return "ambiguous";
   info->path = "selected";
   info->format = requested;
   return NULL;
}
#define UT_CUSTOM_MOCK_ODLaunchMatch
static BOOL utm_ODLaunchMatch(INT type, INT expected)
{
   return expected == NO_DOOR_FILE || expected == type;
}
#define UT_CUSTOM_MOCK_ODLaunchType
#define UT_CUSTOM_MOCK_ODInitReadBBSDevDropFile
#define UT_CUSTOM_MOCK_ODInitReadDoorDrop
#define UT_CUSTOM_MOCK_ODLaunchLines
static unsigned fail, freed, closed;
#define UT_CUSTOM_MOCK_ODDescribeLegacy
static BOOL utm_ODDescribeLegacy(tODLaunch *l)
{
   l->info.format = DOORSYS_DRWY;
   return fail != 7;
}
#define UT_CUSTOM_MOCK_ODLaunchDoor32
#define UT_CUSTOM_MOCK_calloc
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fclose
#define UT_CUSTOM_MOCK_od_free_dropfile
static tODLaunch r;
static tODTextRecord text;
static char copy[64];
static INT format;
static INT utm_ODLaunchType(const char *path) { return format; }
void *utm_calloc(size_t n, size_t size)
{
   UT_ASSERT(n == 1);
   if(size == sizeof(r)) return fail == 1 ? NULL : &r;
   UT_ASSERT(size == sizeof(text));
   return fail == 3 ? NULL : &text;
}
void *utm_malloc(size_t size) { return fail == 2 ? NULL : copy; }
void ODCALL utm_od_free_dropfile(const tODCaller *p) { ++freed; UT_ASSERT_EQ_PTR(&r.info, p); }
BOOL utm_ODInitReadBBSDevDropFile(const char *p, tODLaunch *l)
{
   UT_ASSERT(l == &r && format == BBSDEVDRP);
   return fail != 5;
}
BOOL utm_ODInitReadDoorDrop(char *p, tODLaunch *l)
{
   UT_ASSERT(l == &r && format == DOORDROPINI);
   return TRUE;
}
FILE *utm_fopen(const char *name, const char *mode) { return fail == 4 ? NULL : (FILE *)&text; }
int utm_fclose(FILE *f) { ++closed; return 0; }
static BOOL utm_ODLaunchLines(FILE *f, tODTextRecord *t) { return fail != 5; }
static BOOL utm_ODLaunchDoor32(tODLaunch *l)
{
   l->issue = "endpoint";
   return fail != 6;
}
static void inspect(void)
{
   const tODCaller *p;
   UT_ASSERT(utt_od_inspect_dropfile("x", NO_DOOR_FILE, NULL));
   UT_ASSERT(utt_od_inspect_dropfile(NULL, NO_DOOR_FILE, &p));
   UT_ASSERT(utt_od_inspect_dropfile("", NO_DOOR_FILE, &p));
   format = NO_DOOR_FILE;
   UT_ASSERT(utt_od_inspect_dropfile("x", NO_DOOR_FILE, &p));
   UT_ASSERT(!utt_od_inspect_dropfile("dir", DOOR32SYS, &p));
   UT_ASSERT(p && utm_strcmp(p->path, "selected") == 0);
   freed = closed = 0;
   format = DOOR32SYS;
   UT_ASSERT(utt_od_inspect_dropfile("x", BBSDEVDRP, &p));
   for(fail = 1; fail <= 6; ++fail)
   {
      UT_ASSERT(utt_od_inspect_dropfile("x", NO_DOOR_FILE, &p));
      UT_ASSERT_NULL(p);
   }
   UT_ASSERT_EQ_UINT(5, freed);
   UT_ASSERT(!utt_od_inspect_dropfile("x", DOOR32SYS, &p));
   UT_ASSERT_EQ_UINT(3, closed);
   UT_ASSERT_EQ_PTR(p, &r.info);
   UT_ASSERT_EQ_PTR(p->path, copy);
   format = DOORSYS_GAP;
   UT_ASSERT(utt_od_inspect_dropfile("x", NO_DOOR_FILE, &p));
   fail = 0;
   UT_ASSERT(utt_od_inspect_dropfile("x", DOORSYS_GAP, &p));
   UT_ASSERT(!utt_od_inspect_dropfile("x", NO_DOOR_FILE, &p));
   format = BBSDEVDRP;
   fail = 5;
   UT_ASSERT(utt_od_inspect_dropfile("x", NO_DOOR_FILE, &p));
   fail = 0;
   UT_ASSERT(!utt_od_inspect_dropfile("x", NO_DOOR_FILE, &p));
   format = DOORDROPINI;
   UT_ASSERT(!utt_od_inspect_dropfile("x", NO_DOOR_FILE, &p));
}
static const UTTestCase ut_cases[] = {{"inspection transaction", inspect}};
