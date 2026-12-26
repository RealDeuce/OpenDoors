static void buffered(void)
{
   UT_ASSERT(!utt_ODGetInputBuffered());
   szCurrentSequence[0] = 'A';
   UT_ASSERT(utt_ODGetInputBuffered());
   szCurrentSequence[0] = 0;
   ePendingDoorwayPrefix = kRemoteDoorwayPrefix;
   UT_ASSERT(utt_ODGetInputBuffered());
   ePendingDoorwayPrefix = kNoDoorwayPrefix;
   deferred = TRUE;
   UT_ASSERT(utt_ODGetInputBuffered());
   deferred = FALSE;
   bDoorwaySequence = TRUE;
   UT_ASSERT(utt_ODGetInputBuffered());
}
static const UTTestCase ut_cases[] = {{"lookahead",buffered}};
