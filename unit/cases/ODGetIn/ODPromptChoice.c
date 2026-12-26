static void choices(void)
{
   UT_ASSERT_EQ_INT('~', utt_ODPromptChoice("~", '~'));
   UT_ASSERT_EQ_INT('Y', utt_ODPromptChoice("Yn", 'y'));
   UT_ASSERT_EQ_INT('n', utt_ODPromptChoice("Yn", 'N'));
   UT_ASSERT_EQ_INT('5', utt_ODPromptChoice("5", '5'));
   UT_ASSERT_EQ_INT(0, utt_ODPromptChoice("PQ", 'R'));
   UT_ASSERT_EQ_INT(0, utt_ODPromptChoice("Q", 0x151));
}
static const UTTestCase ut_cases[] = {
   {"case and membership",choices}
};
