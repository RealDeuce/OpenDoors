#define UT_CUSTOM_MOCK_fopen
static int token;
static unsigned attempts;
FILE *utm_fopen(const char *p, const char *mode)
{
   UT_ASSERT(strcmp(mode, "r") == 0);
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
   UT_ASSERT_EQ_PTR(launch.storage, stream.record);
   UT_ASSERT_EQ_UINT(0, stream.line);
   UT_ASSERT_EQ_UINT(2, attempts);
}
static const UTTestCase ut_cases[] = {{"source selection", open_stream}};
