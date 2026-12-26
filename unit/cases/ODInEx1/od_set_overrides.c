#define UT_CUSTOM_MOCK_ODStringCopy
void utm_ODStringCopy(char *dst, const char *src, INT n) { UT_ASSERT(strlen(src) < (size_t)n); strcpy(dst,src); }
#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }

#define UT_CUSTOM_MOCK_ODConfiguredDropPath
#define UT_CUSTOM_MOCK_ODStoreDropPath
char *utm_ODConfiguredDropPath(void) { return pszDoorDropPath ? pszDoorDropPath : od_control.info_path; }
static BOOL fail_store;
BOOL utm_ODStoreDropPath(const char *path, BOOL capture)
{
   UT_ASSERT(capture);
   if(fail_store) return FALSE;
   odOverrides.path = (char *)path;
   return TRUE;
}
static void snapshots(void)
{
   memset(&od_control, 0, sizeof(od_control));
   memset(&odOverrides, 0, sizeof(odOverrides));
   allowed = FALSE;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_SECURITY));
   allowed = TRUE;
   bODInitialized = TRUE;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_SECURITY));
   bODInitialized = FALSE;
   UT_ASSERT(!utt_od_set_overrides(0x8000));
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_COLUMNS));
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_ROWS));
   od_control.user_screenwidth = 132;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_COLUMNS | OD_OVERRIDE_ROWS));
   UT_ASSERT_EQ_INT(0, odOverrides.fields);
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_COLUMNS));
   od_control.user_screen_length = 43;
   od_control.user_screenwidth = 80;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_ROWS));
   UT_ASSERT_EQ_INT(132, odOverrides.columns);
   UT_ASSERT_EQ_INT(43, odOverrides.rows);
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_NODE));
   UT_ASSERT(!(odOverrides.fields & OD_OVERRIDE_LOCAL));
   UT_ASSERT_EQ_INT(0, odOverrides.node);
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_NODE | OD_OVERRIDE_CONNECTION));
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_LOCAL | OD_OVERRIDE_CONNECTION));
   od_control.od_node = 3;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_NODE | OD_OVERRIDE_LOCAL));
   UT_ASSERT_EQ_INT(3, odOverrides.node);
   memset(&odOverrides, 0, sizeof(odOverrides));
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_DROP));
   pszDoorDropPath = "123456789012345678901234567890123456789012345678901234567890/door.sys";
   fail_store = TRUE;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_DROP));
   UT_ASSERT(!odOverrides.fields);
   fail_store = FALSE;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_DROP));
   UT_ASSERT(strcmp(odOverrides.path, pszDoorDropPath) == 0);
   pszDoorDropPath = NULL;
   memset(&odOverrides, 0, sizeof(odOverrides));
   od_control.user_timelimit = -1;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_TIMELEFT));
   od_control.od_maxtime = 1441;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_TIME));
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   UT_ASSERT_EQ_INT(ERR_PARAMETER, od_control.od_error);
   UT_ASSERT_EQ_INT(0, odOverrides.fields);
   od_control.user_timelimit = 0;
   od_control.user_ansi = TRUE;
   od_control.user_avatar = TRUE;
   od_control.user_security = 7;
   od_control.od_node = 9;
   od_control.od_maxtime = 12;
   strcpy(od_control.info_path, "door.sys");
   strcpy(od_control.user_name, "Grace");
   strcpy(od_control.system_name, "BBS");
   strcpy(od_control.user_location, "Home");
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_USERNAME | OD_OVERRIDE_SECURITY
      | OD_OVERRIDE_GRAPHICS | OD_OVERRIDE_LOCATION | OD_OVERRIDE_BBSNAME
      | OD_OVERRIDE_TIMELEFT | OD_OVERRIDE_NODE | OD_OVERRIDE_TIME
      | OD_OVERRIDE_DROP | OD_OVERRIDE_ENCODING | OD_OVERRIDE_SILENT));
   od_control.user_security = 0;
   od_control.user_name[0] = 0;
   od_control.user_avatar = FALSE;
   od_control.user_rip = TRUE;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_SECURITY));
   UT_ASSERT_EQ_INT(0, odOverrides.security);
   UT_ASSERT(odOverrides.ansi && odOverrides.avatar && !odOverrides.rip);
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_GRAPHICS));
   UT_ASSERT(odOverrides.ansi && !odOverrides.avatar && odOverrides.rip);
   UT_ASSERT_EQ_INT(9, odOverrides.node);
   UT_ASSERT(strcmp("Grace", odOverrides.name) == 0);
   UT_ASSERT(odOverrides.fields & OD_OVERRIDE_USERNAME);
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_LOCAL | OD_OVERRIDE_DROP));
   UT_ASSERT(odOverrides.fields & OD_OVERRIDE_DROP);
   UT_ASSERT(odOverrides.fields & OD_OVERRIDE_NODE);
   UT_ASSERT_EQ_INT(9, odOverrides.node);
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_LOCAL));
   UT_ASSERT(!(odOverrides.fields & OD_OVERRIDE_DROP));
   UT_ASSERT_EQ_INT(9, odOverrides.node);
   od_control.od_node = 0;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_NODE));
   od_control.od_node = 9;
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   od_control.od_open_handle = (DWORD_PTR)-1;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   od_control.od_open_handle = 7;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   UT_ASSERT(!(odOverrides.fields & OD_OVERRIDE_LOCAL));
   UT_ASSERT(odOverrides.fields & OD_OVERRIDE_NODE);
   UT_ASSERT(odOverrides.handle == 7);
   od_control.od_node = 0;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_CONNECTION | OD_OVERRIDE_NODE));
   UT_ASSERT(odOverrides.fields & OD_OVERRIDE_CONNECTION);
   UT_ASSERT(!(odOverrides.fields & OD_OVERRIDE_LOCAL));
   od_control.od_node = 9;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_CONNECTION | OD_OVERRIDE_NODE));
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   UT_ASSERT(odOverrides.fields & OD_OVERRIDE_NODE);
   UT_ASSERT_EQ_INT(9, odOverrides.node);
#ifdef ODPLAT_NIX
   od_control.od_disable = DIS_REMOTE_STDIO;
   od_control.od_use_socket = TRUE;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   od_control.od_use_socket = FALSE;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   od_control.od_disable = 0;
   od_control.od_open_handle = 1024;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   od_control.od_use_socket = TRUE;
   UT_ASSERT(utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
   od_control.od_open_handle = (DWORD_PTR)2147483648UL;
   UT_ASSERT(!utt_od_set_overrides(OD_OVERRIDE_CONNECTION));
#endif
#endif
}
static const UTTestCase ut_cases[] = {{"registration", snapshots}};
