#define UT_CUSTOM_MOCK_strcpy
char *utm_strcpy(char *dst, const char *src)
{
   char *out = dst;
   while((*out++ = *src++) != 0) {}
   return dst;
}
#define UT_CUSTOM_MOCK_ODStringCopy
void utm_ODStringCopy(char *dst, const char *src, INT n) { UT_ASSERT(strlen(src) < (size_t)n); utm_strcpy(dst,src); }
#define UT_CUSTOM_MOCK_od_cp437_to_utf8
#define UT_CUSTOM_MOCK_od_set_input_utf8
static BOOL input;
size_t ODCALL utm_od_cp437_to_utf8(char *dst, size_t len, const char *src)
{
   UT_ASSERT(strlen(src) + 1 < len);
   dst[0] = '*';
   utm_strcpy(dst + 1, src);
   return strlen(dst);
}
void ODCALL utm_od_set_input_utf8(BOOL value) { input = value; }

static void applies(void)
{
   memset(&od_control, 0, sizeof(od_control));
   memset(&odOverrides, 0, sizeof(odOverrides));
   od_control.user_security = 55;
   od_control.od_info_type = DOOR32SYS;
   utt_ODApplyOverrides();
   UT_ASSERT_EQ_INT(55, od_control.user_security);
   od_control.user_screenwidth = 80;
   od_control.user_screen_length = 25;
   odOverrides.columns = 132;
   odOverrides.rows = 43;
   odOverrides.fields = OD_OVERRIDE_COLUMNS;
   utt_ODApplyOverrides();
   UT_ASSERT_EQ_INT(80, odOriginal.columns);
   UT_ASSERT_EQ_INT(132, od_control.user_screenwidth);
   UT_ASSERT_EQ_INT(25, od_control.user_screen_length);
   od_control.user_screenwidth = 100;
   odOverrides.fields = OD_OVERRIDE_ROWS;
   utt_ODApplyOverrides();
   UT_ASSERT_EQ_INT(25, odOriginal.rows);
   UT_ASSERT_EQ_INT(43, od_control.user_screen_length);
   UT_ASSERT_EQ_INT(100, od_control.user_screenwidth);
   utm_strcpy(od_control.user_name, "Original");
   od_control.user_ansi = TRUE;
   od_control.user_avatar = TRUE;
   od_control.user_rip = TRUE;
   od_control.user_rip_ver = 7;
   odOverrides.fields = OD_OVERRIDE_USERNAME | OD_OVERRIDE_LOCATION |
      OD_OVERRIDE_SECURITY | OD_OVERRIDE_NODE | OD_OVERRIDE_BBSNAME |
      OD_OVERRIDE_GRAPHICS | OD_OVERRIDE_TIME | OD_OVERRIDE_TIMELEFT |
      OD_OVERRIDE_SILENT | OD_OVERRIDE_ENCODING;
   utm_strcpy(odOverrides.name, "Test");
   utm_strcpy(odOverrides.location, "Home");
   utm_strcpy(odOverrides.system, "BBS");
   odOverrides.node = 9;
   odOverrides.minutes = 35;
   odOverrides.utf8 = TRUE;
   od_control.user_timelimit = 20;
   utt_ODApplyOverrides();
   UT_ASSERT_EQ_INT(20, od_control.user_timelimit);
   UT_ASSERT_EQ_INT(0, od_control.user_security);
   UT_ASSERT_EQ_INT(55, odOriginal.security);
   UT_ASSERT_EQ_INT(9, od_control.od_node);
   UT_ASSERT(strcmp(odOriginal.name, "Original") == 0);
   UT_ASSERT(strcmp(od_control.user_name, "Test") == 0);
   UT_ASSERT(!od_control.user_ansi && input);
   UT_ASSERT(!od_control.user_avatar && !od_control.user_rip);
   UT_ASSERT_EQ_INT(7, od_control.user_rip_ver);
   UT_ASSERT(odOriginal.ansi && odOriginal.avatar && odOriginal.rip);
   odOverrides.ansi = odOverrides.avatar = TRUE;
   od_control.od_info_type = NO_DOOR_FILE;
   utt_ODApplyOverrides();
   UT_ASSERT_EQ_INT(35, od_control.user_timelimit);
   UT_ASSERT(od_control.user_ansi && od_control.user_avatar && !od_control.user_rip);
   odOverrides.avatar = FALSE;
   odOverrides.rip = TRUE;
   od_control.od_info_type = DOORDROPINI;
   utt_ODApplyOverrides();
   UT_ASSERT(od_control.user_ansi && !od_control.user_avatar && od_control.user_rip);
   UT_ASSERT(strcmp(od_control.user_name, "*Test") == 0);
   UT_ASSERT(strcmp(od_control.user_location, "*Home") == 0);
   UT_ASSERT(strcmp(od_control.system_name, "*BBS") == 0);
   od_control.od_info_type = BBSDEVDRP;
   odOverrides.fields = OD_OVERRIDE_USERNAME;
   utt_ODApplyOverrides();
   odOverrides.fields = OD_OVERRIDE_SECURITY;
   utt_ODApplyOverrides();
   od_control.od_info_type = BBSDEVDRP;
   utt_ODApplyOverrides();
   UT_ASSERT(strcmp(od_control.user_name, "*Test") == 0);
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   odOverrides.fields = OD_OVERRIDE_CONNECTION;
   odOverrides.handle = 7;
   odOverrides.socket = TRUE;
   bTelnetSocket = TRUE;
   nLauncherComMethod = kComMethodTelnetSocket;
   od_control.od_force_local = TRUE;
   utt_ODApplyOverrides();
   UT_ASSERT(!od_control.od_force_local && !bTelnetSocket);
   UT_ASSERT(od_control.od_use_socket && od_control.od_open_handle == 7);
   UT_ASSERT_EQ_INT(kComMethodUnspecified, nLauncherComMethod);
   UT_ASSERT(od_control.baud != 0);
   od_control.baud = 9600;
   utt_ODApplyOverrides();
   UT_ASSERT(od_control.baud == 9600);
#endif
}
static const UTTestCase ut_cases[] = {{"apply", applies}};
