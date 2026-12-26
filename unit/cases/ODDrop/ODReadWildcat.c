#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODLoadWildcat
#define UT_CUSTOM_MOCK_ODInitError
#define UT_CUSTOM_MOCK_strerror
static int errors,code,reason;
static INT utm_ODLoadWildcat(const char *p,const char *name,tODWildcat *wc,
   tODHostImage *image,tODControl *control,INT *why)
{
   UT_ASSERT_EQ_PTR(&od_control,control);
   UT_ASSERT_EQ_PTR(&odCompanion,image);
   UT_ASSERT_EQ_PTR(&odWildcat,wc);
   *why=reason;
   return code;
}
char *utm_strerror(int n) { UT_ASSERT_EQ_INT(13,n); return "denied"; }
void utm_ODInitError(char *s)
{
   UT_ASSERT(s && *s);
   if(errors==0 && odWildcat.path) UT_ASSERT_EQ_PTR(odWildcat.path,s);
   ++errors;
}
static void records(void)
{
   UT_ASSERT(utt_ODReadWildcat());
   UT_ASSERT(!errors);
   code=OD_DROP_IO; reason=13; odWildcat.path="node/USERINFO.DAT";
   UT_ASSERT(!utt_ODReadWildcat() && errors==2);
   errors=0; code=OD_DROP_INVALID; reason=0;
   UT_ASSERT(!utt_ODReadWildcat() && errors==2);
   odWildcat.path=NULL;
   UT_ASSERT(!utt_ODReadWildcat() && errors==3);
}
static const UTTestCase ut_cases[]={{"startup diagnostics",records}};
