#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
static void test_name(void)
{
   strcpy(od_control.user_name,"Real");
   UT_ASSERT(!*utt_od_display_name());
   allowed = TRUE;
   UT_ASSERT_EQ_PTR(od_control.user_name,utt_od_display_name());
   strcpy(od_control.user_handle,"Alias");
   UT_ASSERT_EQ_PTR(od_control.user_handle,utt_od_display_name());
}
static const UTTestCase ut_cases[] = {{"alias then name", test_name}};
