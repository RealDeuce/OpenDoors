#define UT_CUSTOM_MOCK_fgetc
#define UT_CUSTOM_MOCK_ferror
static const char *bytes;
static int failed;
int utm_ferror(FILE *file) { (void)file; return failed; }
int utm_fgetc(FILE *file)
{
   UT_ASSERT(file != NULL);
   if(!bytes) return 0;
   return *bytes ? (unsigned char)*bytes++ : EOF;
}
static void lines(void)
{
   static tODTextRecord record;
   tODLegacyStream stream;
   char line[8];
   static char full[256], over[256];
   stream.file = (FILE *)&record;
   memset(over,'0',255);
   bytes = over;
   UT_ASSERT_NULL(utt_ODLegacyGets(full,sizeof(full),&stream));
   bytes = "too many bytes\r\n\nthird\r\n123456\nlast";
   UT_ASSERT(utt_ODLegacyGets(line, 8, &stream) && !strcmp(line,"too ma\n"));
   UT_ASSERT(utt_ODLegacyGets(line, 8, &stream) && !strcmp(line,"\n"));
   UT_ASSERT(utt_ODLegacyGets(line, 8, &stream) && !strcmp(line,"third\n"));
   UT_ASSERT(utt_ODLegacyGets(line, 8, &stream) && !strcmp(line,"123456\n"));
   UT_ASSERT(utt_ODLegacyGets(line, 8, &stream) && !strcmp(line,"last\n"));
   UT_ASSERT_NULL(utt_ODLegacyGets(line, 8, &stream));
   bytes = "bad\rline\n";
   UT_ASSERT_NULL(utt_ODLegacyGets(line, 8, &stream));
   bytes = NULL;
   UT_ASSERT_NULL(utt_ODLegacyGets(line, 8, &stream));
   bytes = "short";
   failed = 1;
   UT_ASSERT_NULL(utt_ODLegacyGets(line, 8, &stream));
   failed = 0;
   stream.file = NULL;
   stream.record = &record;
   stream.line = 0;
   record.count = 3;
   strcpy(record.line[0], "too many bytes");
   strcpy(record.line[2], "third");
   UT_ASSERT_EQ_PTR(line, utt_ODLegacyGets(line, 8, &stream));
   UT_ASSERT(strcmp(line,"too ma\n") == 0);
   UT_ASSERT(utt_ODLegacyGets(line, 8, &stream) && strcmp(line,"\n") == 0);
   UT_ASSERT(utt_ODLegacyGets(line, 8, &stream) && strcmp(line,"third\n") == 0);
   UT_ASSERT_NULL(utt_ODLegacyGets(line, 8, &stream));
}
static const UTTestCase ut_cases[] = {{"saved fields are indivisible", lines}};
