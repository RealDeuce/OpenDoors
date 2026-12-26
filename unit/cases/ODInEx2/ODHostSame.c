#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fgetc
#define UT_CUSTOM_MOCK_ferror
#define UT_CUSTOM_MOCK_fclose
static char *next;
static BOOL failed;
FILE *utm_fopen(const char *p,const char *m) { return (FILE *)next; }
int utm_fgetc(FILE *f) { return *next ? *next++ : EOF; }
int utm_ferror(FILE *f) { return failed; }
int utm_fclose(FILE *f) { return 0; }
static void check(void)
{
   tODHostImage h;
   h.data=(BYTE *)"ab"; h.size=2;
   UT_ASSERT(!utt_ODHostSame("p",&h));
   next="ab"; UT_ASSERT(utt_ODHostSame("p",&h));
   next="abc"; UT_ASSERT(!utt_ODHostSame("p",&h));
   next="xb"; UT_ASSERT(!utt_ODHostSame("p",&h));
   next="ab"; failed=TRUE; UT_ASSERT(!utt_ODHostSame("p",&h));
}
static const UTTestCase ut_cases[]={{"stale",check}};
