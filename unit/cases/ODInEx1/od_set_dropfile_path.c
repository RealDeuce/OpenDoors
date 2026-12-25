#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
#define UT_CUSTOM_MOCK_ODStoreDropPath
static const char *stored;
BOOL utm_ODStoreDropPath(const char *path, BOOL capture)
{
   UT_ASSERT(!capture);
   stored = path;
   return !*path;
}
static void paths(void)
{
   UT_ASSERT(!utt_od_set_dropfile_path("x"));
   allowed = TRUE;
   bODInitialized = TRUE;
   UT_ASSERT(!utt_od_set_dropfile_path("x"));
   UT_ASSERT_NULL(stored);
   UT_ASSERT_EQ_INT(ERR_PARAMETER, od_control.od_error);
   bODInitialized = FALSE;
   UT_ASSERT(!utt_od_set_dropfile_path("long"));
   UT_ASSERT(!strcmp(stored, "long"));
   UT_ASSERT(utt_od_set_dropfile_path(NULL));
   UT_ASSERT(!*stored);
}
static const UTTestCase ut_cases[] = {{"drop file path", paths}};
