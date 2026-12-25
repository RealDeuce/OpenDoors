#define UT_CUSTOM_MOCK_ODWildcatPath
#define UT_CUSTOM_MOCK_ODWildcatCopy
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fclose
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_remove
#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_MoveFileExA
#else
#define UT_CUSTOM_MOCK_rename
#endif
static char temp[] = "node/SYSINFO.NEW";
static int failure, opened, closed, released, replaced, discarded;
static char *utm_ODWildcatPath(const char *name)
{
   UT_ASSERT(!strcmp(name, odWildcat.userInfo ? "USERINFO.NEW" : "SYSINFO.NEW"));
   return failure == 1 ? NULL : temp;
}
void utm_free(void *p) { UT_ASSERT_EQ_PTR(temp, p); ++released; }
FILE *utm_fopen(const char *name, const char *mode)
{
   UT_ASSERT_EQ_PTR(opened ? temp : odWildcat.path, name);
   UT_ASSERT(mode[0] == (opened ? 'w' : 'r') && mode[1] == 'b');
   if(++opened + 1 == failure) return NULL;
   return (FILE *)name;
}
static BOOL utm_ODWildcatCopy(FILE *input, FILE *output, BOOL hangup, time_t end)
{
   UT_ASSERT_EQ_PTR(odWildcat.path, input);
   UT_ASSERT_EQ_PTR(temp, output);
   UT_ASSERT(hangup && end == 180);
   return failure != 4;
}
int utm_fclose(FILE *file) { return ++closed + 4 == failure ? EOF : 0; }
int utm_remove(const char *name)
{
   UT_ASSERT_EQ_INT(2, closed);
   if(name == temp) ++discarded;
   else
   {
      UT_ASSERT_EQ_PTR(odWildcat.path, name);
      if(failure == 7) return -1;
   }
   return 0;
}
#ifdef ODPLAT_WIN32
BOOL WINAPI utm_MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags)
#else
int utm_rename(const char *from, const char *to)
#endif
{
   UT_ASSERT_EQ_INT(2, closed);
   UT_ASSERT_EQ_PTR(temp, from);
   UT_ASSERT_EQ_PTR(odWildcat.path, to);
   ++replaced;
#ifdef ODPLAT_WIN32
   UT_ASSERT_EQ_UINT(MOVEFILE_REPLACE_EXISTING, flags);
   return failure != 8;
#else
   return failure == 8 ? -1 : 0;
#endif
}
static void replace(void)
{
   odWildcat.path = "node/SYSINFO.DAT";
   for(failure = 0; failure <= 8; ++failure)
   {
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
      if(failure == 7) continue;
#endif
      odWildcat.userInfo = (failure == 0);
      opened = closed = released = replaced = discarded = 0;
      od_control.od_error = ERR_NONE;
      utt_ODWriteWildcat(TRUE, 180);
      UT_ASSERT_EQ_INT(failure != 1, released);
      UT_ASSERT_EQ_INT(failure == 0 || failure == 8, replaced);
      UT_ASSERT_EQ_INT(failure >= 4, discarded);
      UT_ASSERT_EQ_INT(failure == 0 ? ERR_NONE : failure == 1 ? ERR_MEMORY :
         failure <= 3 ? ERR_FILEOPEN : ERR_GENERALFAILURE, od_control.od_error);
      UT_ASSERT_EQ_INT(failure == 1 || failure == 2 ? 0 : failure == 3 ? 1 : 2, closed);
   }
}
static const UTTestCase ut_cases[] = {{"replacement failures", replace}};
