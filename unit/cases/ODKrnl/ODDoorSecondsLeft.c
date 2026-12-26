static void boundaries(void)
{
   bAbsoluteDoorLimit = FALSE;
   dwDoorStartSeconds = 100;
   wDoorStartMillis = 500;
   dwDoorLimitSeconds = 5;
   UT_ASSERT_EQ_UINT(5,utt_ODDoorSecondsLeft(100,500));
   UT_ASSERT_EQ_UINT(1,utt_ODDoorSecondsLeft(105,499));
   UT_ASSERT_EQ_UINT(0,utt_ODDoorSecondsLeft(105,500));
   UT_ASSERT_EQ_UINT(0,utt_ODDoorSecondsLeft(106,0));
   bAbsoluteDoorLimit = TRUE;
   dwDoorLimitSeconds = 301;
   UT_ASSERT_EQ_UINT(299,utt_ODDoorSecondsLeft(3,0));
   UT_ASSERT_EQ_UINT(298,utt_ODDoorSecondsLeft(3,500));
   UT_ASSERT_EQ_UINT(0,utt_ODDoorSecondsLeft(302,0));
   UT_ASSERT_EQ_UINT(0,utt_ODDoorSecondsLeft(301,500));
   dwDoorLimitSeconds = (DWORD)0xffffffffUL;
   UT_ASSERT(utt_ODDoorSecondsLeft(0,0) == (DWORD)0xffffffffUL);
}
static const UTTestCase ut_cases[]={{"relative and absolute rounding",boundaries}};
