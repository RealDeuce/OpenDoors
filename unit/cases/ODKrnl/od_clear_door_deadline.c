#define UT_CUSTOM_MOCK_od_set_door_time_limit
static BOOL ok;
BOOL ODCALL utm_od_set_door_time_limit(DWORD seconds,DWORD warning)
{
   UT_ASSERT_EQ_UINT(0,seconds);
   UT_ASSERT_EQ_UINT(0,warning);
   return ok;
}
static void exercise(void)
{
   UT_ASSERT(!utt_od_clear_door_deadline());
   ok=TRUE;
   UT_ASSERT(utt_od_clear_door_deadline());
}
static const UTTestCase ut_cases[]={{"clear either form",exercise}};
