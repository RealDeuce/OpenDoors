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
#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODLaunchNode
#define UT_CUSTOM_MOCK_strncasecmp
#define UT_CUSTOM_MOCK_strnicmp
static INT utm_ODLaunchNode(const char *name) { return name[7] == '!' ? -1 : 1; }
#ifdef ODPLAT_NIX
int utm_strncasecmp(const char *a, const char *b, size_t n)
#else
int utm_strnicmp(const char *a, const char *b, size_t n)
#endif
{
   while(n && *a && *a == *b) { ++a; ++b; --n; }
   return n ? (BYTE)*a - (BYTE)*b : 0;
}
static void names(void)
{
   UT_ASSERT_EQ_INT(BBSDEVDRP, utt_ODLaunchType("BBSDEV.DRP"));
   UT_ASSERT_EQ_INT(DOOR32SYS, utt_ODLaunchType("dir/DOOR32.SYS"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType("oldDOOR32.SYS"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType("dir/archive.ini"));
   UT_ASSERT_EQ_INT(DORINFO1, utt_ODLaunchType("dir/DORINFOA.DEF"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType("DORINFO!.DEF"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType("DORINFOA.BAD"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType("ANOTHER1.DEF"));
   UT_ASSERT_EQ_INT(CHAINTXT, utt_ODLaunchType("CHAIN.TXT"));
   UT_ASSERT_EQ_INT(DOORSYS_GAP, utt_ODLaunchType("DOOR.SYS"));
   UT_ASSERT_EQ_INT(CALLINFO, utt_ODLaunchType("CALLINFO.BBS"));
   UT_ASSERT_EQ_INT(TRIBBSSYS, utt_ODLaunchType("TRIBBS.SYS"));
   UT_ASSERT_EQ_INT(SFDOORSDAT, utt_ODLaunchType("SFDOORS.DAT"));
   UT_ASSERT_EQ_INT(SFDOORSDAT, utt_ODLaunchType("SFMAIN.DAT"));
   UT_ASSERT_EQ_INT(SFDOORSDAT, utt_ODLaunchType("SFFILE.DAT"));
   UT_ASSERT_EQ_INT(SFDOORSDAT, utt_ODLaunchType("SFMESS.DAT"));
   UT_ASSERT_EQ_INT(SFDOORSDAT, utt_ODLaunchType("SFSYSOP.DAT"));
#ifndef ODPLAT_NIX
   UT_ASSERT_EQ_INT(DOOR32SYS, utt_ODLaunchType("C:DOOR32.SYS"));
   UT_ASSERT_EQ_INT(DOOR32SYS, utt_ODLaunchType("a\\DOOR32.SYS"));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE, utt_ODLaunchType(""));
#endif
}
static const UTTestCase ut_cases[] = {{"whole filenames", names}};
