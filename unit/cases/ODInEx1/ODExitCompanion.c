#define UT_CUSTOM_MOCK_opendir
#define UT_CUSTOM_MOCK_readdir
#define UT_CUSTOM_MOCK_closedir
#define UT_CUSTOM_MOCK_strcasecmp
#define UT_CUSTOM_MOCK_strcpy
#define UT_CUSTOM_MOCK_strlen
#include "../ODLog/errno_mock.h"

static struct dirent entry;
static unsigned index_in_dir, closes;
static BOOL missing, duplicate, denied, broken;
static const char *expected;
static const char *mixed = "DoRiNFo1.DeF";

size_t utm_strlen(const char *p)
{
   size_t n = 0;
   while(p[n]) ++n;
   return n;
}
char *utm_strcpy(char *p, const char *s)
{
   char *out = p;
   while((*out++ = *s++) != 0) {}
   return p;
}
int utm_strcasecmp(const char *p, const char *s)
{
   while(*p && (*p == *s || *p + 32 == *s)) { ++p; ++s; }
   return (unsigned char)*p - (unsigned char)*s;
}
DIR *utm_opendir(const char *dir)
{
   UT_ASSERT_EQ_INT(0,utm_strcasecmp(dir,expected));
   index_in_dir = 0;
   return denied ? NULL : (DIR *)&entry;
}
struct dirent *utm_readdir(DIR *dir)
{
   UT_ASSERT_EQ_PTR(&entry,dir);
   if(!index_in_dir) utm_strcpy(entry.d_name,"dorinfo2.def");
   else if(!missing && index_in_dir == 1) utm_strcpy(entry.d_name,mixed);
   else if(duplicate && index_in_dir == 2) utm_strcpy(entry.d_name,"dorinfo1.def");
   else
   {
      if(broken) ut_errno_value = EIO;
      return NULL;
   }
   ++index_in_dir;
   return &entry;
}
int utm_closedir(DIR *dir)
{
   UT_ASSERT_EQ_PTR(&entry,dir);
   ut_errno_value = EINVAL;
   ++closes;
   return 0;
}
static void sibling(void)
{
   char path[40] = "node*/EXITINFO.BBS";
   expected = "node*/";
   denied = TRUE;
   UT_ASSERT(!utt_ODExitCompanion(path,"dorinfo1.def"));
   UT_ASSERT_EQ_INT('d',path[6]);
   denied = FALSE;
   utm_strcpy(path,"node*/EXITINFO.BBS");
   UT_ASSERT(utt_ODExitCompanion(path,"dorinfo1.def"));
   UT_ASSERT_EQ_INT('D',path[6]);
   UT_ASSERT_EQ_INT('i',path[9]);
   expected = ".";
   utm_strcpy(path,"exitinfo.bbs");
   duplicate = TRUE;
   UT_ASSERT(!utt_ODExitCompanion(path,"dorinfo1.def"));
   UT_ASSERT_EQ_INT(EEXIST, ut_errno_value);
   duplicate = FALSE;
   missing = TRUE;
   utm_strcpy(path,"exitinfo.bbs");
   UT_ASSERT(!utt_ODExitCompanion(path,"dorinfo1.def"));
   missing = FALSE;
   broken = TRUE;
   utm_strcpy(path,"exitinfo.bbs");
   UT_ASSERT(!utt_ODExitCompanion(path,"dorinfo1.def"));
   UT_ASSERT_EQ_UINT(4,closes);
}
static const UTTestCase ut_cases[] = {{"unique sibling",sibling}};
