#define UT_CUSTOM_MOCK_fgetc
#define UT_CUSTOM_MOCK_ungetc
#define UT_CUSTOM_MOCK_ferror
static const char *next;
static char line[128];
static BOOL failed, nul;
int utm_fgetc(FILE *file) { return nul ? 0 : *next ? (BYTE)*next++ : EOF; }
int utm_ungetc(int ch, FILE *file) { UT_ASSERT(*--next == ch); return ch; }
int utm_ferror(FILE *file) { return failed; }
static void lines(void)
{
   FILE *file = (FILE *)line;
   next = "abc\r\n\n 9 \r\nX\rZ\r";
   UT_ASSERT(utt_ODWildcatLine(file, line, 3, FALSE) && !strcmp(line, "abc"));
   next = "abcd\n";
   UT_ASSERT(!utt_ODWildcatLine(file, line, 3, FALSE));
   next = "\n 9 \r\nX\rZ\r";
   UT_ASSERT(utt_ODWildcatLine(file, line, 126, TRUE) && !strcmp(line, "\r\n"));
   UT_ASSERT(utt_ODWildcatLine(file, line, 126, TRUE) && !strcmp(line, " 9 \r\n"));
   UT_ASSERT(utt_ODWildcatLine(file, line, 126, TRUE) && !strcmp(line, "X\rZ\r"));
   UT_ASSERT(!utt_ODWildcatLine(file, line, 126, TRUE));
   next = "last\032ignored";
   UT_ASSERT(utt_ODWildcatLine(file, line, 126, FALSE) && !strcmp(line, "last\032ignored"));
   UT_ASSERT(!utt_ODWildcatLine(file, line, 126, TRUE));
   nul=TRUE; UT_ASSERT(!utt_ODWildcatLine(file,line,126,FALSE)); nul=FALSE;
   next = "short";
   failed = TRUE;
   UT_ASSERT(!utt_ODWildcatLine(file, line, 126, TRUE));
}
static const UTTestCase ut_cases[] = {{"bounded DOS lines", lines}};
