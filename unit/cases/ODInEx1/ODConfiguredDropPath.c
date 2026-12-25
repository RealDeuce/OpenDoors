static void paths(void)
{
   UT_ASSERT_EQ_PTR(od_control.info_path, utt_ODConfiguredDropPath());
   pszDoorDropPath = "long";
   UT_ASSERT_EQ_PTR(pszDoorDropPath, utt_ODConfiguredDropPath());
   strcpy(od_control.info_path, "changed");
   UT_ASSERT_EQ_PTR(od_control.info_path, utt_ODConfiguredDropPath());
}
static const UTTestCase ut_cases[] = {{"drop file path", paths}};
