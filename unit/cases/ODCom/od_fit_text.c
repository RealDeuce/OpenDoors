static void counted(void)
{
   char text[] = "  \033\0R\007en\202e\177 !   ";
   char spaces[] = " \001 ";
   UT_ASSERT_EQ_UINT(0, utt_od_fit_text(NULL, 0, 8));
   UT_ASSERT_EQ_UINT(0, utt_od_fit_text(text, sizeof(text), 0));
   UT_ASSERT_EQ_UINT(0, utt_od_fit_text(spaces, sizeof(spaces), 10));
   UT_ASSERT_EQ_UINT(7, utt_od_fit_text(text, sizeof(text), 100));
   UT_ASSERT(!memcmp(text, "Ren\202e !", 7));
   UT_ASSERT_EQ_UINT(5, utt_od_fit_text(text, 7, 6));
   UT_ASSERT_EQ_UINT(4, utt_od_fit_text(text, 5, 4));
   UT_ASSERT(!memcmp(text, "Ren\202", 4));
}
static const UTTestCase ut_cases[] = {{"counted CP437", counted}};
