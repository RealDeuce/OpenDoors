static void decimal(void)
{
   WORD n;
   UT_ASSERT(!utt_ODLegacyNumber("", &n));
   UT_ASSERT(!utt_ODLegacyNumber("1a", &n));
   UT_ASSERT(!utt_ODLegacyNumber("-1", &n));
   UT_ASSERT(utt_ODLegacyNumber("0009223372036854775850", &n));
   UT_ASSERT_EQ_UINT(42,n);
   UT_ASSERT(utt_ODLegacyNumber("18446744073709551616", &n));
   UT_ASSERT_EQ_UINT(0,n);
}
static const UTTestCase ut_cases[] = {{"decimal", decimal}};
