#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODFindLaunch
static const char *utm_ODFindLaunch(const char *dir, const INT *formats,
   WORD count, tODLaunch *launch)
{
   if(*formats == NO_DOOR_FILE)
   {
      launch->failure = OD_DROP_AMBIGUOUS;
      return "ambiguous";
   }
   launch->info.path = "selected";
   launch->expected = launch->info.format =
      *formats == DOORSYS_GAP ? *formats : formats[count-1];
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
#include "../ODLog/errno_mock.h"
#define UT_CUSTOM_MOCK_ferror
static int open_error;
static unsigned fail, freed, closed;
static INT category;
int utm_ferror(FILE *file) { return fail == 8; }
static char failed[64];
static INT reason;
static const char *probe(const char *path,INT mode,const INT *types,WORD count,
   const tODCaller **record,INT *kind)
{
   return utt_od_inspect_dropfile_detailed(path,mode,types,count,record,kind,
      failed,sizeof(failed),&reason);
}
static const char *detect(const char *path, INT type, const tODCaller **out)
{
   return probe(path, OD_DROP_DETECT, &type, 1, out, &category);
}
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
   if(size == sizeof(r)) { memset(&r,0,sizeof(r)); return fail == 1 ? NULL : &r; }
   UT_ASSERT(size == sizeof(text));
   return fail == 3 ? NULL : &text;
}
void *utm_malloc(size_t size) { return fail == 2 ? NULL : copy; }
void ODCALL utm_od_free_dropfile(const tODCaller *p) { ++freed; ut_errno_value=0; UT_ASSERT_EQ_PTR(&r.info, p); }
BOOL utm_ODInitReadBBSDevDropFile(const char *p, tODLaunch *l)
{
   UT_ASSERT(l == &r && l->info.format == BBSDEVDRP);
   return fail != 5;
}
BOOL utm_ODInitReadDoorDrop(char *p, tODLaunch *l)
{
   UT_ASSERT(l == &r && format == DOORDROPINI);
   return TRUE;
}
FILE *utm_fopen(const char *name, const char *mode) { ut_errno_value = open_error; return fail == 4 ? NULL : (FILE *)&text; }
int utm_fclose(FILE *f) { ++closed; return 0; }
static BOOL utm_ODLaunchLines(FILE *f, tODTextRecord *t) { return fail != 5 && fail != 8; }
static BOOL blank;
static BOOL utm_ODLaunchDoor32(tODLaunch *l, BOOL allow)
{
   blank = allow;
   l->issue = "endpoint";
   return fail != 6;
}
static void inspect(void)
{
   const tODCaller *p;
   INT list[2] = {DORINFO1,DOOR32SYS};
   UT_ASSERT(probe("d", OD_DROP_SEARCH, NULL, 2, &p, &category));
   UT_ASSERT(probe("d", OD_DROP_SEARCH, list, 0, &p, &category));
   UT_ASSERT(probe("x", OD_DROP_READ, list, 2, &p, &category));
   UT_ASSERT(probe("x", 77, list, 1, &p, &category));
   UT_ASSERT_EQ_INT(OD_DROP_INVALID,category);
   list[0] = NO_DOOR_FILE;
   UT_ASSERT(probe("x", OD_DROP_READ, list, 1, &p, &category));
   list[0] = BBSDEVDRP;
   format = DOOR32SYS;
   UT_ASSERT(!probe("d",OD_DROP_SEARCH,list,2,&p,&category));
   UT_ASSERT_EQ_INT(DOOR32SYS,p->format);
   UT_ASSERT(!probe("x",OD_DROP_READ,list,1,&p,NULL));
   UT_ASSERT_EQ_INT(BBSDEVDRP,p->format);
   list[0] = DOORSYS_DRWY;
   UT_ASSERT(!probe("x",OD_DROP_READ,list,1,&p,&category));
   UT_ASSERT_EQ_INT(OD_DROP_OK,category);
   list[0] = DOORSYS_WILDCAT;
   UT_ASSERT(probe("x",OD_DROP_READ,list,1,&p,&category));
   UT_ASSERT_EQ_INT(OD_DROP_MISMATCH,category);
   list[0] = DOORSYS_GAP;
   list[1] = DOORSYS_DRWY;
   UT_ASSERT(!probe("d",OD_DROP_SEARCH,list,2,&p,&category));
   UT_ASSERT_EQ_INT(OD_DROP_OK,category);
   list[1] = DOORSYS_WILDCAT;
   UT_ASSERT(probe("d",OD_DROP_SEARCH,list,2,&p,&category));
   UT_ASSERT_EQ_INT(OD_DROP_MISMATCH,category);
   list[1] = NO_DOOR_FILE;
   UT_ASSERT(!probe("d",OD_DROP_SEARCH,list,2,&p,&category));
   fail = 8;
   UT_ASSERT(detect("x",DOOR32SYS,&p));
   UT_ASSERT_EQ_INT(OD_DROP_IO, category);
   fail = 4;
   open_error = ENOENT;
   UT_ASSERT(detect("x",DOOR32SYS,&p));
   UT_ASSERT_EQ_INT(OD_DROP_MISSING, category);
   UT_ASSERT_EQ_INT(ENOENT,ut_errno_value);
   UT_ASSERT(reason == ENOENT && !utm_strcmp(failed,"x"));
   UT_ASSERT(probe("d",OD_DROP_SEARCH,&format,1,&p,&category));
   UT_ASSERT_EQ_INT(OD_DROP_IO, category);
   UT_ASSERT(reason == ENOENT && !utm_strcmp(failed,"selected"));
   open_error = EACCES;
   UT_ASSERT(probe("d",OD_DROP_SEARCH,&format,1,&p,&category));
   UT_ASSERT(!utm_strcmp(failed,"selected"));
   UT_ASSERT(utt_od_inspect_dropfile_detailed("x",OD_DROP_READ,&format,1,&p,NULL,NULL,0,NULL));
   UT_ASSERT(utt_od_inspect_dropfile_detailed("x",OD_DROP_READ,&format,1,&p,NULL,failed,1,NULL));
   UT_ASSERT(!*failed);
   UT_ASSERT(utt_od_inspect_dropfile_detailed("x",OD_DROP_READ,&format,1,&p,NULL,failed,0,NULL));
   UT_ASSERT(detect("x",DOOR32SYS,&p));
   UT_ASSERT_EQ_INT(OD_DROP_IO, category);
   fail = 0;
   UT_ASSERT(detect("x", NO_DOOR_FILE, NULL));
   UT_ASSERT(detect(NULL, NO_DOOR_FILE, &p));
   UT_ASSERT(detect("", NO_DOOR_FILE, &p));
   format = NO_DOOR_FILE;
   UT_ASSERT(detect("x", NO_DOOR_FILE, &p));
   UT_ASSERT(!detect("dir", DOOR32SYS, &p));
   UT_ASSERT(p && utm_strcmp(p->path, "selected") == 0);
   freed = closed = 0;
   format = DOOR32SYS;
   UT_ASSERT(detect("x", BBSDEVDRP, &p));
   UT_ASSERT_EQ_INT(OD_DROP_MISMATCH,category);
   fail = 1;
   UT_ASSERT(utt_od_inspect_dropfile_detailed("x",OD_DROP_READ,&format,1,&p,NULL,NULL,0,NULL));
   for(fail = 1; fail <= 6; ++fail)
   {
      UT_ASSERT(detect("x", NO_DOOR_FILE, &p));
      UT_ASSERT_NULL(p);
   }
   UT_ASSERT_EQ_UINT(5, freed);
   UT_ASSERT(!detect("x", DOOR32SYS, &p));
   UT_ASSERT_EQ_UINT(3, closed);
   UT_ASSERT_EQ_PTR(p, &r.info);
   UT_ASSERT_EQ_PTR(p->path, copy);
   UT_ASSERT(!blank);
   UT_ASSERT(!probe("x", OD_DROP_READ | OD_DROP_ALLOW_BLANK_ACCOUNT,
      &format, 1, &p, &category));
   UT_ASSERT(blank);
   UT_ASSERT_EQ_INT(OD_DROP_OK, category);
   format = DOORSYS_GAP;
   UT_ASSERT(detect("x", NO_DOOR_FILE, &p));
   fail = 0;
   UT_ASSERT(detect("x", DOORSYS_GAP, &p));
   UT_ASSERT(!detect("x", NO_DOOR_FILE, &p));
   format = BBSDEVDRP;
   fail = 5;
   UT_ASSERT(detect("x", NO_DOOR_FILE, &p));
   fail = 0;
   UT_ASSERT(!detect("x", NO_DOOR_FILE, &p));
   format = DOORDROPINI;
   UT_ASSERT(!detect("x", NO_DOOR_FILE, &p));
}
static const UTTestCase ut_cases[] = {{"inspection transaction", inspect}};
