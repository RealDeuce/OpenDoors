static void encode_cells(void)
{
   char text[5];
   memset(text, 0, sizeof(text));
   UT_ASSERT_EQ_INT(1, utt_ODPromptEncode(text, 'X'));
   UT_ASSERT_EQ_INT('X', text[0]);
   UT_ASSERT_EQ_INT(2, utt_ODPromptEncode(text, 0xe9));
   UT_ASSERT(!strcmp(text, "\303\251"));
   UT_ASSERT_EQ_INT(3, utt_ODPromptEncode(text, 0x20ac));
   UT_ASSERT(!strcmp(text, "\342\202\254"));
   UT_ASSERT_EQ_INT(4, utt_ODPromptEncode(text, 0x1f511UL));
   UT_ASSERT(!strcmp(text, "\360\237\224\221"));
}
static const UTTestCase ut_cases[] = {
   {"UTF-8 scalar widths",encode_cells}
};
