#define UT_CUSTOM_MOCK_fgets
char *utm_fgets(char *s, int n, FILE *f)
{
   UT_ASSERT(n == 8 && f != NULL);
   *s = '*';
   return s;
}
static void lines(void)
{
   static tODTextRecord record;
   tODLegacyStream stream;
   char line[8];
   stream.file = (FILE *)&record;
   UT_ASSERT_EQ_PTR(line, utt_ODLegacyGets(line, 8, &stream));
   UT_ASSERT(line[0] == '*');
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
