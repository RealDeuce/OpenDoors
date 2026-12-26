static void seconds(void)
{
   UT_ASSERT_EQ_INT(900,utt_ODLegacySeconds("\t3609"));
   UT_ASSERT_EQ_INT(-975,utt_ODLegacySeconds(" \t-309.75 "));
   UT_ASSERT_EQ_INT(0,utt_ODLegacySeconds("0"));
   UT_ASSERT_EQ_INT(975,utt_ODLegacySeconds("  +309.75"));
   UT_ASSERT_EQ_INT(900,utt_ODLegacySeconds("+309"));
   UT_ASSERT_EQ_INT(578,utt_ODLegacySeconds("   2225.78"));
   UT_ASSERT_EQ_INT(5900,utt_ODLegacySeconds("1859\n"));
   UT_ASSERT_EQ_INT(-99,utt_ODLegacySeconds("-120.99"));
   UT_ASSERT_EQ_INT(0,utt_ODLegacySeconds("bad"));
   UT_ASSERT_EQ_INT(0,utt_ODLegacySeconds("0."));
   UT_ASSERT_EQ_INT(0,utt_ODLegacySeconds("0.a"));
   UT_ASSERT_EQ_INT(0,utt_ODLegacySeconds("0.0"));
   UT_ASSERT_EQ_INT(0,utt_ODLegacySeconds("0.0a"));
}
static const UTTestCase ut_cases[]={{"centisecond residue",seconds}};
