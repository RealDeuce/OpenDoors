#include "../ODLog/errno_mock.h"
#define UT_CUSTOM_MOCK_ODWildcatCopy
#define UT_CUSTOM_MOCK_ODCommitReturn
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fclose
#define UT_CUSTOM_MOCK_tmpfile
#define UT_CUSTOM_MOCK_fseek
#define UT_CUSTOM_MOCK_ODHostSame
static int fail, copies, opened, committed;
BOOL utm_ODHostSame(const char *path,const tODHostImage *image)
{
   UT_ASSERT_EQ_PTR(odWildcat.path,path);
   return fail!=9;
}
FILE *utm_fopen(const char *p,const char *m) { errno=13; return fail==1 ? NULL:(FILE *)p; }
FILE *utm_tmpfile(void) { return ++opened+1==fail ? NULL:(FILE *)&opened; }
int utm_fclose(FILE *f) { return fail==4; }
int utm_fseek(FILE *f,long offset,int origin) { return fail==5; }
static BOOL utm_ODWildcatCopy(FILE *in,FILE *out,BOOL hangup,time_t end,const tODControl *state)
{
   UT_ASSERT_EQ_INT(copies,!!hangup);
   UT_ASSERT_EQ_PTR(copies ? &od_control : odHostControl,state);
   return ++copies+5!=fail;
}
BOOL utm_ODCommitReturn(const char *path,const tODHostImage *h,FILE *a,FILE *b,BOOL bin)
{
   UT_ASSERT_EQ_PTR(&odCompanion,h);
   ++committed;
   return fail!=8;
}
static void replace(void)
{
   static tODControl saved;
   odWildcat.path = "node/SYSINFO.DAT";
   utt_ODWriteWildcat(TRUE,180);
   UT_ASSERT(!committed);
   UT_ASSERT_EQ_INT(ERR_FILEOPEN,od_control.od_error);
   odHostControl = &saved;
   for(fail=0;fail<=9;++fail)
   {
      opened=copies=committed=0;
      od_control.od_error=ERR_NONE;
      utt_ODWriteWildcat(TRUE,180);
      if(fail==1) UT_ASSERT_EQ_INT(13,errno);
      UT_ASSERT_EQ_INT(!fail||fail==8,committed);
      UT_ASSERT_EQ_INT(!fail ? ERR_NONE : (fail==1||fail==9) ? ERR_FILEOPEN : ERR_GENERALFAILURE,od_control.od_error);
   }
}
static const UTTestCase ut_cases[]={{"verified companion",replace}};
