#include <stdarg.h>
#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODWildcatLine
#define UT_CUSTOM_MOCK_difftime
#define UT_CUSTOM_MOCK_fputs
#define UT_CUSTOM_MOCK_sprintf
static tODControl sample;
static int reads, writes, short_at, fail_at;
static const char *expected[] = {
   "My Station\r\n", "19200\r\n", " 03 \r\n", "Y\r\n", "N\r\n",
   "28\r\n", "14\r\n", " 03 \r\n", " 03 \r\n", " 03 \r\n", "-32768\r\n",
   "-1\r\n", "-2\r\n", "N\r\n", " 03 \r\n", " 03 \r\n", " 03 \r\n",
   " 03 \r\n", " 03 \r\n"
};
static BOOL utm_ODWildcatLine(FILE *file, char *line, INT limit, BOOL copy)
{
   UT_ASSERT(copy && limit == 126);
   /* Fill the entire allowed buffer, including the normalized CRLF. */
   memset(line, 'X', limit);
   utm_strcpy(line + limit, "\r\n");
   utm_strcpy(line, " 03 \r\n");
   return ++reads != short_at;
}
double utm_difftime(time_t end, time_t start) { return (double)end - (double)start; }
int utm_sprintf(char *line, const char *format, ...)
{
   int length;
   va_list args;
   va_start(args, format);
   length = vsprintf(line, format, args);
   va_end(args);
   return length;
}
int utm_fputs(const char *line, FILE *file)
{
   UT_ASSERT(writes < 19 && !utm_strcmp(line, expected[writes]));
   return ++writes == fail_at ? EOF : 0;
}
static BOOL copy_fields(BOOL hangup, time_t end)
{
   reads = writes = 0;
   return utt_ODWildcatCopy((FILE *)&reads, (FILE *)&writes, hangup, end, &sample);
}
static void fields(void)
{
   nStartupUnixTime = 100;
   utm_strcpy(sample.system_name, "My Station");
   odWildcat.lines = 19;
   odWildcat.rate = 19200;
   odWildcat.banked = 14;
   odWildcat.menu = -1;
   odWildcat.door = -2;
   sample.user_msg_area = 32768U;
   sample.user_timelimit = 27;
   sample.user_ansi = TRUE;
   UT_ASSERT(copy_fields(FALSE, 219));
   UT_ASSERT_EQ_INT(19, writes);
   UT_ASSERT_EQ_INT(27, sample.user_timelimit);
   sample.user_rip = TRUE;
   sample.user_error_free = TRUE;
   odWildcat.rate = 0;
   expected[1] = "LOCAL\r\n";
   expected[3] = "R\r\n";
   expected[4] = "Y\r\n";
   expected[5] = "26\r\n";
   expected[13] = "Y\r\n";
   UT_ASSERT(copy_fields(TRUE, 39));
   sample.user_rip = sample.user_ansi = FALSE;
   sample.user_timelimit = 32767;
   expected[3] = "N\r\n";
   expected[5] = "-32768\r\n";
   UT_ASSERT(copy_fields(TRUE, 160));
   odWildcat.lines = 18;
   UT_ASSERT(copy_fields(TRUE, 160) && writes == 18);
   odWildcat.lines = 19;
   short_at = 19;
   UT_ASSERT(!copy_fields(TRUE, 160) && writes == 18);
   fail_at = 8;
   UT_ASSERT(!copy_fields(TRUE, 160) && reads == 8);
}
static void user_fields(void)
{
   static const char *const user[] = {
      "Caller\r\n", "LOCAL\r\n", " 03 \r\n", "Y\r\n", "N\r\n",
      " 03 \r\n", " 03 \r\n", "28\r\n", " 03 \r\n", "11\r\n",
      " 03 \r\n", " 03 \r\n", " 03 \r\n", " 03 \r\n", "Alias\r\n",
      "Y\r\n", "12\r\n", "70000\r\n"
   };
   int i;
   short_at = fail_at = 0;
   for(i=0; i<18; ++i) expected[i] = user[i];
   nStartupUnixTime = 100;
   odWildcat.lines = 18;
   odWildcat.userInfo = TRUE;
   odWildcat.rate = 0;
   utm_strcpy(sample.user_name, "Caller");
   utm_strcpy(sample.user_handle, "Alias");
   sample.user_error_free = FALSE;
   sample.user_ansi = sample.user_rip = TRUE;
   sample.user_timelimit = 27;
   sample.user_msg_area = 11;
   sample.user_downloads = 12;
   sample.user_downk = 70000UL;
   UT_ASSERT(copy_fields(TRUE, 160) && writes == 18);
}
static const UTTestCase ut_cases[] = {
   {"regenerated and copied fields", fields}, {"user record", user_fields}
};
