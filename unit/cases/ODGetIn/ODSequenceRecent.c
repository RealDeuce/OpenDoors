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
   tODInputDeadline start, next;
   start.dwSeconds = now = 17;
   start.wMilliseconds = 800;
   fraction = 900;
   UT_ASSERT(utt_ODSequenceRecent(&start,NULL));
   now = 18;
   fraction = 49;
   UT_ASSERT(utt_ODSequenceRecent(&start,NULL));
   ++fraction;
   UT_ASSERT(!utt_ODSequenceRecent(&start,NULL));
   next.dwSeconds = 18;
   next.wMilliseconds = 49;
   UT_ASSERT(utt_ODSequenceRecent(&start,&next));
   ++next.wMilliseconds;
   UT_ASSERT(!utt_ODSequenceRecent(&start,&next));
   now = 20;
   UT_ASSERT(!utt_ODSequenceRecent(&start,NULL));
}
static const UTTestCase ut_cases[] = {{"interbyte interval", cutoff}};
