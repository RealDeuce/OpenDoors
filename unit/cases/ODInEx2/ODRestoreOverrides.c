#define UT_CUSTOM_MOCK_strcpy
char *utm_strcpy(char *dst, const char *src)
{
   char *out = dst;
   while((*out++ = *src++) != 0) {}
   return dst;
}
#define UT_CUSTOM_MOCK_strcmp
int utm_strcmp(const char *a, const char *b) { while(*a && *a == *b) { ++a; ++b; } return *a - *b; }

static void restores(void)
{
   memset(&od_control, 0, sizeof(od_control));
   memset(&odOverrides, 0, sizeof(odOverrides));
   memset(&odOriginal, 0, sizeof(odOriginal));
   odOriginal.security = 10;
   odOriginal.node = 5;
   odOriginal.ansi = TRUE;
   utm_strcpy(odOriginal.name, "Original");
   utm_strcpy(odOriginal.location, "Home");
   utm_strcpy(odOriginal.system, "BBS");
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(0, od_control.user_security);
   odOverrides.fields = OD_OVERRIDE_USERNAME | OD_OVERRIDE_SECURITY |
      OD_OVERRIDE_NODE | OD_OVERRIDE_LOCATION | OD_OVERRIDE_GRAPHICS |
      OD_OVERRIDE_BBSNAME;
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(10, od_control.user_security);
   UT_ASSERT_EQ_INT(5, od_control.od_node);
   UT_ASSERT(od_control.user_ansi);
   UT_ASSERT(utm_strcmp("Original", od_control.user_name) == 0);
   UT_ASSERT(utm_strcmp("Home", od_control.user_location) == 0);
   UT_ASSERT(utm_strcmp("BBS", od_control.system_name) == 0);
   od_control.user_security = 12;
   utm_strcpy(od_control.user_name, "Changed");
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(12, od_control.user_security);
   UT_ASSERT(utm_strcmp("Changed", od_control.user_name) == 0);
}
static const UTTestCase ut_cases[] = {{"writeback", restores}};
