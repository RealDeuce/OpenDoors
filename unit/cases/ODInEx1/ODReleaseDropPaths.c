#define UT_CUSTOM_MOCK_free
static char storage[5];
static unsigned released;
void utm_free(void *ptr)
{
   if(ptr) released |= 1U << ((char *)ptr - storage);
}
static void paths(void)
{
   pszDoorDropPath = storage;
   odOverrides.path = storage + 1;
   odOverrides.fields = OD_OVERRIDE_DROP | OD_OVERRIDE_NODE;
   szDropFilePath = storage + 2;
   szExitinfoBBSPath = storage + 3;
   odWildcat.path = storage + 4;
   odWildcat.lines = 19;
   utt_ODReleaseDropPaths();
   UT_ASSERT_NULL(odWildcat.path);
   UT_ASSERT(!odWildcat.lines);
   UT_ASSERT_EQ_UINT(31, released);
   UT_ASSERT_NULL(pszDoorDropPath);
   UT_ASSERT_NULL(odOverrides.path);
   UT_ASSERT_NULL(szDropFilePath);
   UT_ASSERT_NULL(szExitinfoBBSPath);
   UT_ASSERT_EQ_UINT(OD_OVERRIDE_NODE, odOverrides.fields);
}
static const UTTestCase ut_cases[] = {{"drop file path", paths}};
