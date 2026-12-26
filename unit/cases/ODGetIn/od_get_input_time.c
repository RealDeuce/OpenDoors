static void timestamp(void)
{
   DWORD seconds = 7;
   WORD fraction = 88;
   odInputArrival.dwSeconds = odInputArrival.wMilliseconds = 0;
   utt_od_get_input_time(&seconds, &fraction);
   UT_ASSERT(!seconds && !fraction);
   odInputArrival.dwSeconds = 16;
   odInputArrival.wMilliseconds = 87;
   utt_od_get_input_time(NULL, &fraction);
   UT_ASSERT_EQ_UINT(87, fraction);
   utt_od_get_input_time(&seconds, NULL);
   UT_ASSERT_EQ_UINT(16, seconds);
}
static const UTTestCase ut_cases[] = {{"event time",timestamp}};
