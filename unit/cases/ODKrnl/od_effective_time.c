#define UT_CUSTOM_MOCK_od_sample_time
INT ODCALL utm_od_sample_time(DWORD *s, DWORD *at, WORD *ms)
{
   UT_ASSERT(!at && !ms);
   *s=23;
   return OD_TIME_BBS;
}
static void legacy(void)
{
   DWORD n=0;
   UT_ASSERT_EQ_INT(OD_TIME_BBS,utt_od_effective_time(&n));
   UT_ASSERT_EQ_UINT(23,n);
}
static const UTTestCase ut_cases[]={{"unchanged budget",legacy}};
