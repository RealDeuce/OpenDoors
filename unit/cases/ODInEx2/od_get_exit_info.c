static void saved_exit(void)
{
   bExitInfoReady = FALSE;
   UT_ASSERT_NULL(utt_od_get_exit_info());
   exitInfo.errorlevel = -23;
   bExitInfoReady = TRUE;
   UT_ASSERT_EQ_PTR(&exitInfo, utt_od_get_exit_info());
   UT_ASSERT_EQ_INT(-23, utt_od_get_exit_info()->errorlevel);
}
static const UTTestCase ut_cases[] = {{"saved exit", saved_exit}};
