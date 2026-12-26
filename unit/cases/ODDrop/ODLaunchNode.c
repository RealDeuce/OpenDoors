#include "drop_strings.h"
static void suffix(void)
{
   UT_ASSERT_EQ_INT(-1, utt_ODLaunchNode("short"));
   UT_ASSERT_EQ_INT(0, utt_ODLaunchNode("C:/DORINFO0.DEF"));
   UT_ASSERT_EQ_INT(9, utt_ODLaunchNode("DORINFO9.DEF"));
   UT_ASSERT_EQ_INT(10, utt_ODLaunchNode("dorinfoA.def"));
   UT_ASSERT_EQ_INT(35, utt_ODLaunchNode("dorinfoz.def"));
   UT_ASSERT_EQ_INT(-1, utt_ODLaunchNode("dorinfo{.def"));
   UT_ASSERT_EQ_INT(-1, utt_ODLaunchNode("dorinfo:.def"));
   UT_ASSERT_EQ_INT(-1, utt_ODLaunchNode("dorinfo/.def"));
   UT_ASSERT_EQ_INT(-1, utt_ODLaunchNode("dorinfo_.def"));
}
static const UTTestCase ut_cases[] = {{"DOS node suffix", suffix}};
