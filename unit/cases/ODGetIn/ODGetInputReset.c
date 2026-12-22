static void drops_buffered_sequence_and_doorway_prefix(void)
{
   szCurrentSequence[0] = 27;
   szCurrentSequence[1] = '[';
   szCurrentSequence[2] = 0;
   bDoorwaySequence = TRUE;
   ePendingDoorwayPrefix = kRemoteDoorwayPrefix;
   utt_ODGetInputReset();
   UT_ASSERT_EQ_INT(0, szCurrentSequence[0]);
   UT_ASSERT(!bDoorwaySequence);
   UT_ASSERT_EQ_INT(kNoDoorwayPrefix, ePendingDoorwayPrefix);
}

static const UTTestCase ut_cases[] = {
   {"discard pending translation", drops_buffered_sequence_and_doorway_prefix}
};
