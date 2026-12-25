static void runtime_only(void)
{
   eODLifecycleState = kODLifecycleNeverStarted;
   UT_ASSERT(!utt_od_set_silent(TRUE));
   UT_ASSERT_EQ_INT(ERR_GENERALFAILURE, od_control.od_error);
   eODLifecycleState = kODLifecycleActive;
   UT_ASSERT(utt_od_set_silent(TRUE) && od_control.od_silent_mode);
   UT_ASSERT(utt_od_set_silent(FALSE) && !od_control.od_silent_mode);
   bExitInfoReady = TRUE;
   UT_ASSERT(!utt_od_set_silent(TRUE));
   eODLifecycleState = kODLifecycleTerminal;
   UT_ASSERT(!utt_od_set_silent(TRUE));
   UT_ASSERT(!od_control.od_silent_mode);
}
static const UTTestCase ut_cases[] = {{"runtime only", runtime_only}};
