static void match(void)
{
   UT_ASSERT(utt_ODLaunchMatch(DOORSYS_GAP, NO_DOOR_FILE));
   UT_ASSERT(utt_ODLaunchMatch(DORINFO1, DORINFO1));
   UT_ASSERT(utt_ODLaunchMatch(DOORSYS_GAP, DOORSYS_WILDCAT));
   UT_ASSERT(utt_ODLaunchMatch(DOORSYS_GAP, DOORSYS_DRWY));
   UT_ASSERT(!utt_ODLaunchMatch(DOORSYS_GAP, DORINFO1));
   UT_ASSERT(!utt_ODLaunchMatch(DOOR32SYS, DOORSYS_DRWY));
}
static const UTTestCase ut_cases[] = {{"preliminary format restriction", match}};
