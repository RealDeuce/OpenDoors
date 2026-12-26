#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODParseOpenHandle
static tODLaunch launch;
static tODTextRecord text;
BOOL utm_ODParseOpenHandle(const char *s, DWORD_PTR *out)
{
   if(*s < '0' || *s > '9') return FALSE;
   *out = 0;
   while(*s) *out = *out * 10 + (*s++ - '0');
   return TRUE;
}
static void records(void)
{
   unsigned i;
   launch.storage = &text;
   for(i = 0; i < 11; ++i) utm_strcpy(text.line[i], "1");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   text.count = 11;
   utm_strcpy(text.line[4], "2147483647");
   utm_strcpy(text.line[5], "MiXed");
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[8], "-3");
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   UT_ASSERT_EQ_INT(-3,(INT16)text.value[8]);
   utm_strcpy(text.line[8], "-32768");
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[8], "-32769");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[8], "-+1");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[8], "-");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[8], "1");
   text.count = 12;
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   text.count = 11;
   text.line[4][0] = 0;
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   UT_ASSERT(utt_ODLaunchDoor32(&launch, TRUE));
   UT_ASSERT(!*launch.info.id && !*launch.info.number && !text.value[4]);
   utm_strcpy(text.line[4], " ");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, TRUE));
   utm_strcpy(text.line[4], "0");
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   UT_ASSERT(!utm_strcmp("0", launch.info.id));
   UT_ASSERT_EQ_PTR(text.line[5], launch.info.name);
   UT_ASSERT_EQ_PTR(text.line[4], launch.info.number);
   UT_ASSERT(utm_strcmp("serial", launch.info.connection) == 0);
   utm_strcpy(text.line[0], "2");
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   UT_ASSERT(utm_strcmp("telnet", launch.info.connection) == 0);
   utm_strcpy(text.line[1], "bad");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[0], "0");
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   UT_ASSERT(utm_strcmp("local", launch.info.connection) == 0);
   utm_strcpy(text.line[4], "2147483648");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   UT_ASSERT(utm_strcmp("account number", launch.issue) == 0);
   utm_strcpy(text.line[4], "+4");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[4], "4");
   utm_strcpy(text.line[9], "4");
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[9], "5");
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
   utm_strcpy(text.line[9], "1");
   text.line[7][0] = 0;
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, TRUE));
   utm_strcpy(text.line[7], "1");
   text.line[5][0] = 0;
   UT_ASSERT(utt_ODLaunchDoor32(&launch, FALSE));
   text.line[6][0] = 0;
   UT_ASSERT(!utt_ODLaunchDoor32(&launch, FALSE));
}
static const UTTestCase ut_cases[] = {{"strict DOOR32", records}};
