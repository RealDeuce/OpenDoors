#define UT_CUSTOM_MOCK_strcasecmp
#define UT_CUSTOM_MOCK_stricmp
#define UT_CUSTOM_MOCK_ODLauncherFileType
static int compare(const char *a, const char *b)
{
   while(*a && *a == *b) { ++a; ++b; }
   return (BYTE)*a - (BYTE)*b;
}
INT utm_ODLauncherFileType(const char *p)
{
   return !compare(p, "BBSDEV.DRP") ? BBSDEVDRP : NO_DOOR_FILE;
}
#ifdef ODPLAT_NIX
int utm_strcasecmp(const char *a, const char *b) { return compare(a,b); }
#else
int utm_stricmp(const char *a, const char *b) { return compare(a,b); }
#endif
static void names(void)
{
   UT_ASSERT_EQ_INT(BBSDEVDRP, utt_ODLaunchType("BBSDEV.DRP"));
   UT_ASSERT_EQ_INT(DOOR32SYS, utt_ODLaunchType("dir/DOOR32.SYS"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType("oldDOOR32.SYS"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType("dir/archive.ini"));
#ifndef ODPLAT_NIX
   UT_ASSERT_EQ_INT(DOOR32SYS, utt_ODLaunchType("C:DOOR32.SYS"));
   UT_ASSERT_EQ_INT(DOOR32SYS, utt_ODLaunchType("a\\DOOR32.SYS"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType(""));
#endif
}
static const UTTestCase ut_cases[] = {{"whole filenames", names}};
