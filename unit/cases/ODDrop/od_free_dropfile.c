#define UT_CUSTOM_MOCK_free
static tODLaunch test_record;
static unsigned released;
void utm_free(void *p)
{
   if(p == &test_record) released |= 1;
   if(p == test_record.storage) released |= 2;
   if(p == test_record.info.path) released |= 4;
}
static void release(void)
{
   test_record.info.path = "path";
   test_record.storage = &test_record.storage;
   utt_od_free_dropfile(NULL);
   UT_ASSERT(!released);
   utt_od_free_dropfile(&test_record.info);
   UT_ASSERT_EQ_UINT(7, released);
}
static const UTTestCase ut_cases[] = {{"owned storage", release}};
