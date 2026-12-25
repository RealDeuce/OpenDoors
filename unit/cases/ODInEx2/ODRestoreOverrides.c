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
   odOverrides.fields = OD_OVERRIDE_COLUMNS | OD_OVERRIDE_ROWS;
   odOriginal.columns = 80;
   odOriginal.rows = 25;
   odOverrides.columns = 132;
   odOverrides.rows = 43;
   od_control.user_screenwidth = 132;
   od_control.user_screen_length = 43;
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(80, od_control.user_screenwidth);
   UT_ASSERT_EQ_INT(25, od_control.user_screen_length);
   od_control.user_screenwidth = 100;
   od_control.user_screen_length = 43;
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(100, od_control.user_screenwidth);
   UT_ASSERT_EQ_INT(25, od_control.user_screen_length);
   od_control.user_screenwidth = 132;
   od_control.user_screen_length = 50;
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(80, od_control.user_screenwidth);
   UT_ASSERT_EQ_INT(50, od_control.user_screen_length);
   odOverrides.fields = 0;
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
   /* Changing just one flag selects a new mode. Never mix that mode
    * with flags from the original record. */
   odOriginal.ansi = FALSE;
   odOverrides.ansi = TRUE;
   od_control.user_avatar = TRUE;
   utt_ODRestoreOverrides();
   UT_ASSERT(od_control.user_ansi && od_control.user_avatar);
   od_control.user_avatar = FALSE;
   od_control.user_rip = TRUE;
   utt_ODRestoreOverrides();
   UT_ASSERT(od_control.user_ansi && od_control.user_rip);
   od_control.user_ansi = FALSE;
   od_control.user_rip = FALSE;
   odOriginal.ansi = 8;
   odOriginal.avatar = 2;
   utt_ODRestoreOverrides();
   UT_ASSERT(!od_control.user_ansi && !od_control.user_avatar);
   od_control.user_ansi = TRUE;
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(8, od_control.user_ansi);
   UT_ASSERT_EQ_INT(2, od_control.user_avatar);
   odOriginal.avatar = 0;
   odOriginal.rip = TRUE;
   od_control.user_ansi = TRUE;
   od_control.user_avatar = FALSE;
   utt_ODRestoreOverrides();
   UT_ASSERT(!od_control.user_avatar && od_control.user_rip);
   od_control.user_security = 12;
   utm_strcpy(od_control.user_name, "Changed");
   utt_ODRestoreOverrides();
   UT_ASSERT_EQ_INT(12, od_control.user_security);
   UT_ASSERT(utm_strcmp("Changed", od_control.user_name) == 0);
}
static const UTTestCase ut_cases[] = {{"writeback", restores}};
