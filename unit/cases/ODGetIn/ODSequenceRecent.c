#define UT_CUSTOM_MOCK_ODSessionTimeGet
static DWORD now;
static WORD fraction;
void utm_ODSessionTimeGet(DWORD *seconds, WORD *ms)
{
   *seconds = now;
   *ms = fraction;
}
static void cutoff(void)
{
   tODInputDeadline start;
   start.dwSeconds = now = 17;
   start.wMilliseconds = 800;
   fraction = 900;
   UT_ASSERT(utt_ODSequenceRecent(&start));
   now = 18;
   fraction = 49;
   UT_ASSERT(utt_ODSequenceRecent(&start));
   ++fraction;
   UT_ASSERT(!utt_ODSequenceRecent(&start));
   now = 20;
   UT_ASSERT(!utt_ODSequenceRecent(&start));
}
static const UTTestCase ut_cases[] = {{"interbyte interval", cutoff}};
