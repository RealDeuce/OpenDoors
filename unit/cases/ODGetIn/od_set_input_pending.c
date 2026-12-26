static void queued(void)
{
   utt_od_set_input_pending(TRUE);
   UT_ASSERT(bindingPending);
   utt_od_set_input_pending(FALSE);
   UT_ASSERT(!bindingPending);
}
static const UTTestCase ut_cases[] = {{"binding replay", queued}};
