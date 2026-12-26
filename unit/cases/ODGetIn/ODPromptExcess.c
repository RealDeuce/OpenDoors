static void excess(void)
{
   UT_ASSERT_EQ_UINT(0,utt_ODPromptExcess(1,TRUE));
   UT_ASSERT_EQ_UINT(1,utt_ODPromptExcess(0,FALSE));
   UT_ASSERT_EQ_UINT(65535U,utt_ODPromptExcess(65534U,FALSE));
   UT_ASSERT_EQ_UINT(65535U,utt_ODPromptExcess(65535U,TRUE));
   UT_ASSERT_EQ_UINT(65535U,utt_ODPromptExcess(65535U,FALSE));
}
static const UTTestCase ut_cases[] = {
   {"saturates until the terminator",excess}
};
