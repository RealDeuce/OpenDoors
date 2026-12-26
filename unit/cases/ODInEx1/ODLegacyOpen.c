#include "../ODLog/errno_mock.h"
#include <setjmp.h>
static jmp_buf on_error;
static int fail;
#define UT_CUSTOM_MOCK_exit
void utm_exit(int code) { longjmp(on_error,1); }
#define UT_CUSTOM_MOCK_ODInitError
void utm_ODInitError(char *text) {}
#define UT_CUSTOM_MOCK_fclose
int utm_fclose(FILE *f) {return 0;}
#define UT_CUSTOM_MOCK_free
void utm_free(void *p) {}
#define UT_CUSTOM_MOCK_ODHostMatches
BOOL utm_ODHostMatches(const tODHostImage *i,const tODTextRecord *r) {return fail!=3;}
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_ODHostRead
#define UT_CUSTOM_MOCK_ODCheckPrimary
BOOL utm_ODHostRead(FILE *f,tODHostImage *i) { return fail!=1; }
BOOL utm_ODCheckPrimary(FILE *f,const char *s) { return fail!=2; }
static int token;
static unsigned attempts;
FILE *utm_fopen(const char *p, const char *mode)
{
   UT_ASSERT(strcmp(mode, "rb") == 0);
   errno=ENOENT;
   return attempts++ ? NULL : (FILE *)&token;
}
static void open_stream(void)
{
   tODLegacyStream stream;
   static tODLaunch launch;
   UT_ASSERT_EQ_PTR(&stream, utt_ODLegacyOpen(&stream, "file"));
   UT_ASSERT_EQ_PTR(&token, stream.file);
   UT_ASSERT_NULL(utt_ODLegacyOpen(&stream, "file"));
   launch.storage = &launch.storage;
   pendingLaunch = &launch;
   UT_ASSERT_EQ_PTR(&stream, utt_ODLegacyOpen(&stream, "gone"));
   UT_ASSERT_NULL(stream.file);
   UT_ASSERT_EQ_INT(ENOENT,odPrimaryReason);
   UT_ASSERT_EQ_PTR(launch.storage, stream.record);
   UT_ASSERT_EQ_UINT(0, stream.line);
   UT_ASSERT_EQ_UINT(3, attempts);
   for(fail=0;fail<4;++fail)
   {
      attempts=0;
      UT_ASSERT_EQ_PTR(&stream,utt_ODLegacyOpen(&stream,"saved"));
   }
   pendingLaunch=NULL;
   for(fail=1;fail<=2;++fail)
   {
      attempts=0;
      if(!setjmp(on_error)) { utt_ODLegacyOpen(&stream,"bad"); UT_ASSERT(FALSE); }
   }
}
static const UTTestCase ut_cases[] = {{"source selection", open_stream}};
