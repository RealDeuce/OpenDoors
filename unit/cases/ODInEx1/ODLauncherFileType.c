#define UT_CUSTOM_MOCK_strcasecmp
#define UT_CUSTOM_MOCK_stricmp
static int ut_casecmp(const char *left, const char *right)
{
   while(*left != '\0' || *right != '\0')
   {
      int l = *left++;
      int r = *right++;
      if(l >= 'a' && l <= 'z') l -= 'a' - 'A';
      if(r >= 'a' && r <= 'z') r -= 'a' - 'A';
      if(l != r) return l - r;
   }
   return 0;
}

#ifdef ODPLAT_NIX
int utm_strcasecmp(const char *left, const char *right)
{
   return ut_casecmp(left, right);
}
#else
int utm_stricmp(const char *left, const char *right)
{
   return ut_casecmp(left, right);
}
#endif

static void names(void)
{
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLauncherFileType(""));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLauncherFileType("other.ini"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLauncherFileType("node/old-doordrop.ini"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLauncherFileType("node/other.drp"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLauncherFileType("node/old-bbsdev.drp"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLauncherFileType("bbsdev.drp/"));
   UT_ASSERT_EQ_INT(DOORDROPINI, utt_ODLauncherFileType("DOORDROP.INI"));
   UT_ASSERT_EQ_INT(DOORDROPINI, utt_ODLauncherFileType("node/DoorDrop.Ini"));
   UT_ASSERT_EQ_INT(BBSDEVDRP, utt_ODLauncherFileType("BBSDEV.DRP"));
   UT_ASSERT_EQ_INT(BBSDEVDRP, utt_ODLauncherFileType("/one/two/BbsDev.drp"));
#ifdef ODPLAT_NIX
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLauncherFileType("node\\bbsdev.drp"));
#else
   UT_ASSERT_EQ_INT(BBSDEVDRP, utt_ODLauncherFileType("C:\\node\\bbsdev.drp"));
   UT_ASSERT_EQ_INT(DOORDROPINI, utt_ODLauncherFileType("C:doordrop.ini"));
#endif
}
static const UTTestCase ut_cases[] = {{"launcher filenames", names}};
