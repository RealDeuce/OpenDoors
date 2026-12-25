#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
#define UT_CUSTOM_MOCK_strlen
#define UT_CUSTOM_MOCK_strcpy
size_t utm_strlen(const char *s) { size_t n = 0; while(s[n]) ++n; return n; }
char *utm_strcpy(char *out, const char *s)
{
   char *start = out;
   while((*out++ = *s++) != 0) {}
   return start;
}
#define UT_CUSTOM_MOCK_ODConfiguredDropPath
char *utm_ODConfiguredDropPath(void) { return "abc"; }
static void paths(void)
{
   char out[4] = "xyz";
   UT_ASSERT(!utt_od_get_dropfile_path(out, 4));
   allowed = TRUE;
   UT_ASSERT_EQ_UINT(4, utt_od_get_dropfile_path(NULL, 0));
   UT_ASSERT(!utt_od_get_dropfile_path(NULL, 4));
   UT_ASSERT(!utt_od_get_dropfile_path(out, 0));
   UT_ASSERT(!utt_od_get_dropfile_path(out, 3));
   UT_ASSERT_EQ_UINT(ERR_PARAMETER, od_control.od_error);
   UT_ASSERT(!strcmp(out, "xyz"));
   UT_ASSERT_EQ_UINT(4, utt_od_get_dropfile_path(out, 4));
   UT_ASSERT(!strcmp(out, "abc"));
}
static const UTTestCase ut_cases[] = {{"drop file path", paths}};
