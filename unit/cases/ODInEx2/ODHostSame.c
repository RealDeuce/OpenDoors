#include "../ODLog/errno_mock.h"
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fgetc
#define UT_CUSTOM_MOCK_ferror
#define UT_CUSTOM_MOCK_fclose
static char *next;
static BOOL failed;
static int read_error=13;
FILE *utm_fopen(const char *p,const char *m) { errno=ENOENT; return (FILE *)next; }
int utm_fgetc(FILE *f) { return *next ? *next++ : EOF; }
int utm_ferror(FILE *f) { errno=read_error; return failed; }
int utm_fclose(FILE *f) { errno=42; return 0; }
static void check(void)
{
   tODHostImage h;
   h.data=(BYTE *)"ab"; h.size=2;
   UT_ASSERT(!utt_ODHostSame("p",&h));
   UT_ASSERT_EQ_INT(ENOENT,errno);
   next="ab"; UT_ASSERT(utt_ODHostSame("p",&h));
   next="abc"; UT_ASSERT(!utt_ODHostSame("p",&h));
   UT_ASSERT_EQ_INT(0,errno);
   next="xb"; UT_ASSERT(!utt_ODHostSame("p",&h));
   next="ab"; failed=TRUE; UT_ASSERT(!utt_ODHostSame("p",&h));
   UT_ASSERT_EQ_INT(13,errno);
   read_error=0; next="ab";
   UT_ASSERT(!utt_ODHostSame("p",&h));
   UT_ASSERT_EQ_INT(EIO,errno);
}
static const UTTestCase ut_cases[]={{"stale",check}};
