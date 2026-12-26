#define UT_CUSTOM_MOCK_free
static tODLaunch record;
static unsigned released;
void utm_free(void *p)
{
   if(p == &record) released |= 1;
   if(p == record.storage) released |= 2;
   if(p == record.info.path) released |= 4;
}
static void release(void)
{
   record.info.path = "path";
   record.storage = &record.storage;
   utt_od_free_dropfile(NULL);
   UT_ASSERT(!released);
   utt_od_free_dropfile(&record.info);
   UT_ASSERT_EQ_UINT(7, released);
}
static const UTTestCase ut_cases[] = {{"owned storage", release}};
