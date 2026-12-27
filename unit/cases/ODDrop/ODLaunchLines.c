#include "drop_strings.h"
#define UT_CUSTOM_MOCK_fgetc
#define UT_CUSTOM_MOCK_ferror
static tODTextRecord test_data;
static const char *input;
static int test_nul, bad;
int utm_fgetc(FILE *f) { return test_nul ? 0 : *input ? (BYTE)*input++ : EOF; }
int utm_ferror(FILE *f) { return bad; }
static BOOL read_lines(const char *s)
{
   input = s;
   return utt_ODLaunchLines((FILE *)&test_data, &test_data);
}
static void lines(void)
{
   char buf[260];
   UT_ASSERT(read_lines("one\r\ntwo\n\nend"));
   UT_ASSERT_EQ_UINT(4, test_data.count);
   UT_ASSERT(utm_strcmp(test_data.line[0], "one") == 0);
   UT_ASSERT(!*test_data.line[2] && utm_strcmp(test_data.line[3], "end") == 0);
   UT_ASSERT(read_lines("a\r\n\032") && test_data.count == 2 && test_data.line[1][0] == 26);
   UT_ASSERT(!read_lines("bad\rcr\n"));
   memset(buf, 'x', 255);
   buf[255] = 0;
   UT_ASSERT(!read_lines(buf));
   buf[254] = 0;
   UT_ASSERT(read_lines(buf));
   test_nul = 1;
   UT_ASSERT(!read_lines(""));
   test_nul = 0;
   bad = 1;
   UT_ASSERT(!read_lines("x"));
   bad = 0;
   memset(buf, '\n', 65);
   buf[65] = 0;
   UT_ASSERT(!read_lines(buf));
   buf[64] = 0;
   UT_ASSERT(read_lines(buf));
}
static const UTTestCase ut_cases[] = {{"record boundaries", lines}};
