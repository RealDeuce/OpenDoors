#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
static void capabilities(void)
{
   od_control.user_avatar = FALSE;
   od_control.user_ansi = TRUE;
   allowed = FALSE;
   UT_ASSERT(!utt_od_supports_color());
   allowed = TRUE;
   UT_ASSERT(utt_od_supports_color());
   od_control.user_ansi = FALSE;
   UT_ASSERT(!utt_od_supports_color());
   od_control.user_avatar = TRUE;
   UT_ASSERT(utt_od_supports_color());
   bDoorDropMono = TRUE;
   UT_ASSERT(!utt_od_supports_color());
}
static const UTTestCase ut_cases[] = {{"terminal modes", capabilities}};
