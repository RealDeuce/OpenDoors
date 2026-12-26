#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
static void bounds(void)
{
   od_control.user_screenwidth = 80;
   od_control.user_screen_length = 23;
   UT_ASSERT(!utt_od_terminal_fits(80,23));
   allowed = TRUE;
   UT_ASSERT(utt_od_terminal_fits(80,23));
   UT_ASSERT(!utt_od_terminal_fits(81,23));
   UT_ASSERT(!utt_od_terminal_fits(80,24));
   UT_ASSERT(!utt_od_terminal_fits(0,1));
   UT_ASSERT(!utt_od_terminal_fits(1,0));
}
static const UTTestCase ut_cases[] = {{"configured viewport", bounds}};
