#define utm_strlen length_of
#include "drop_strings.h"
#undef utm_strlen
size_t utm_strlen(const char *s) { return *s == '!' ? INT_MAX : length_of(s); }
#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_GetFileAttributesA
static DWORD attr = FILE_ATTRIBUTE_DIRECTORY;
DWORD WINAPI utm_GetFileAttributesA(LPCSTR path) { (void)path; return attr; }
#endif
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
static char test_out[64];
static int token;
void *utm_malloc(size_t n) { UT_ASSERT(n <= sizeof(test_out)); return fail == 2 ? NULL : test_out; }
void utm_free(void *p) { UT_ASSERT_EQ_PTR(p,test_out); ++released; }
#ifdef ODPLAT_NIX
#include "../ODLog/errno_mock.h"
#define UT_CUSTOM_MOCK_opendir
#define UT_CUSTOM_MOCK_readdir
#define UT_CUSTOM_MOCK_closedir
static struct dirent ent;
DIR *utm_opendir(const char *dir)
{
   reads = 0;
   ut_errno_value = fail == 3 ? ENOENT : EACCES;
   return fail == 3 || fail == 6 ? NULL : (DIR *)&token;
}
struct dirent *utm_readdir(DIR *d)
{
   if(!entries[reads])
   {
      if(fail == 4) ut_errno_value = EIO;
      return NULL;
   }
   utm_strcpy(ent.d_name,entries[reads++]);
   return &ent;
}
int utm_closedir(DIR *d) { ++closed; return 0; }
#else
tODResult utm_ODDirOpen(const char *path, WORD a, tODDirHandle *d)
{
   UT_ASSERT(strstr(path,"*.*") != NULL);
   UT_ASSERT(!(a & DIR_ATTRIB_SYSTEM));
   *d = ODPTR2HANDLE(&token, int);
   reads = 0;
   if(fail == 6) return kODRCGeneralFailure;
   return fail == 3 ? kODRCNoMatch : kODRCSuccess;
}
tODResult utm_ODDirRead(tODDirHandle d, tODDirEntry *e)
{
   if(!entries[reads]) return fail == 4 ? kODRCGeneralFailure : kODRCEndOfFile;
   utm_strcpy(e->szFileName, entries[reads++]);
   return kODRCSuccess;
}
void utm_ODDirClose(tODDirHandle d) { ++closed; }
#endif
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
static tODLaunch selected;
static const char *find(const char *dir, INT format, tODCaller *r)
{
   const char *why = utt_ODFindLaunch(dir,&format,1,&selected);
   *r = selected.info;
   return why;
}
static void search(void)
{
   tODCaller r;
   INT order[2] = {DOOR32SYS,BBSDEVDRP};
   UT_ASSERT(find("!", NO_DOOR_FILE, &r));
   UT_ASSERT(find("dir", NO_DOOR_FILE, &r));
   UT_ASSERT_EQ_INT(OD_DROP_MISSING,selected.failure);
   entries[0] = "ignore";
   entries[1] = "a";
   entries[2] = "b";
   UT_ASSERT(find("dir", NO_DOOR_FILE, &r));
   entries[3] = "b";
   UT_ASSERT(find("dir", DOOR32SYS, &r));
   UT_ASSERT_EQ_INT(OD_DROP_AMBIGUOUS,selected.failure);
   entries[3] = NULL;
   UT_ASSERT(!find("dir", DOOR32SYS, &r));
   UT_ASSERT_EQ_INT(DOOR32SYS, r.format);
   UT_ASSERT(utm_strcmp(r.path, "dir/b") == 0);
   entries[2] = NULL;
   UT_ASSERT(!find("d[?]*\\", NO_DOOR_FILE, &r));
   UT_ASSERT_EQ_INT(BBSDEVDRP, r.format);
   UT_ASSERT_EQ_INT(5, closed);
   for(fail = 2; fail <= 5; ++fail)
      UT_ASSERT(find("dir", NO_DOOR_FILE, &r));
   UT_ASSERT_EQ_INT(6, released);
   fail = 6;
   UT_ASSERT(find("dir", DOOR32SYS, &r));
   UT_ASSERT_EQ_INT(OD_DROP_IO,selected.failure);
   fail = 3;
   UT_ASSERT(find("dir", DOOR32SYS, &r));
   UT_ASSERT_EQ_INT(OD_DROP_MISSING,selected.failure);
   fail = 0;
#ifdef ODPLAT_WIN32
   fail = 3;
   attr = FILE_ATTRIBUTE_NORMAL;
   UT_ASSERT(find("file", DOOR32SYS, &r));
   UT_ASSERT_EQ_INT(OD_DROP_IO,selected.failure);
   attr = INVALID_FILE_ATTRIBUTES;
   fail = 3;
   UT_ASSERT(find("absent",DOOR32SYS,&r));
   UT_ASSERT_EQ_INT(OD_DROP_MISSING,selected.failure);
   attr = FILE_ATTRIBUTE_DIRECTORY;
   fail = 0;
#endif
   entries[0] = "c";
   UT_ASSERT(!find("dir", DOORSYS_DRWY, &r));
   entries[0] = entries[1] = "a";
   entries[2] = "b";
   UT_ASSERT(!utt_ODFindLaunch("dir",order,2,&selected));
   UT_ASSERT_EQ_INT(DOOR32SYS,selected.info.format);
   entries[0] = "b";
   entries[2] = NULL;
   UT_ASSERT(!utt_ODFindLaunch("dir",order,2,&selected));
   UT_ASSERT_EQ_INT(DOOR32SYS,selected.info.format);
}
static const UTTestCase ut_cases[] = {{"unambiguous directory", search}};
