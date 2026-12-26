#define UT_CUSTOM_MOCK_fclose
static int token, closed;
int utm_fclose(FILE *f) { UT_ASSERT_EQ_PTR(&token, f); ++closed; return 0; }
static void close_stream(void)
{
   tODLegacyStream s;
   s.file = (FILE *)&token;
   utt_ODLegacyClose(&s);
   s.file = NULL;
   utt_ODLegacyClose(&s);
   UT_ASSERT_EQ_INT(1, closed);
}
static const UTTestCase ut_cases[] = {{"borrowed memory", close_stream}};
