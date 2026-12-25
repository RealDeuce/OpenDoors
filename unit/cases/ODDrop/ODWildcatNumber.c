static void numbers(void)
{
   UT_ASSERT(utt_ODWildcatNumber("") == 0);
   UT_ASSERT(utt_ODWildcatNumber("LOCAL") == 0);
   UT_ASSERT(utt_ODWildcatNumber(" \t+019200bps") == 19200);
   UT_ASSERT(utt_ODWildcatNumber("-2") == 4294967294UL);
   UT_ASSERT(utt_ODWildcatNumber("4294967297") == 1);
   UT_ASSERT(utt_ODWildcatNumber("\0169") == 0);
}
static const UTTestCase ut_cases[] = {{"DOS decimal prefix", numbers}};
