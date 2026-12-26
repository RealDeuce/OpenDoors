static void drops_buffered_sequence_and_doorway_prefix(void)
{
   szCurrentSequence[0] = 27;
   szCurrentSequence[1] = '[';
   szCurrentSequence[2] = 0;
   bDoorwaySequence = TRUE;
   ePendingDoorwayPrefix = kRemoteDoorwayPrefix;
   nUTF8 = 2;
   deferred = TRUE;
   abPromptCR[0] = abPromptCR[1] = TRUE;
   utt_ODGetInputReset();
   UT_ASSERT(!deferred);
   UT_ASSERT(!abPromptCR[0] && !abPromptCR[1]);
   UT_ASSERT_EQ_UINT(0, nUTF8);
   UT_ASSERT_EQ_INT(0, szCurrentSequence[0]);
   UT_ASSERT(!bDoorwaySequence);
   UT_ASSERT_EQ_INT(kNoDoorwayPrefix, ePendingDoorwayPrefix);
}

static const UTTestCase ut_cases[] = {
   {"discard pending translation", drops_buffered_sequence_and_doorway_prefix}
};
