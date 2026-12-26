#define UT_CUSTOM_MOCK_ODSessionTimeGet
#define UT_CUSTOM_MOCK_ODSyncAPIEntry
#define UT_CUSTOM_MOCK_ODSyncAPIExit

#define UT_CUSTOM_MOCK_od_get_exit_info
static tODExitInfo snapshot;
static BOOL closing;
const tODExitInfo *ODCALL utm_od_get_exit_info(void)
{
   return closing ? &snapshot : NULL;
}

static int depth;
static int reads;

void utm_ODSyncAPIEntry(void)
{
   ++depth;
}

void utm_ODSyncAPIExit(void)
{
   --depth;
}

void utm_ODSessionTimeGet(DWORD *seconds, WORD *milliseconds)
{
   UT_ASSERT_EQ_INT(1, depth);
   *seconds = 10 + ++reads;
   *milliseconds = 950;
}

static void replaces_and_clears(void)
{
   eODLifecycleState = kODLifecycleActive;
   od_control.user_timelimit = 45;
   od_control.od_maxtime_deduction = 5;
   bAbsoluteDoorLimit = TRUE;
   UT_ASSERT(utt_od_set_door_time_limit(300, 60));
   UT_ASSERT(!bAbsoluteDoorLimit);
   UT_ASSERT_EQ_UINT(11, dwDoorStartSeconds);
   UT_ASSERT_EQ_UINT(950, wDoorStartMillis);
   UT_ASSERT_EQ_UINT(300, dwDoorLimitSeconds);
   UT_ASSERT_EQ_UINT(60, dwDoorWarningSeconds);
   UT_ASSERT(utt_od_set_door_time_limit(10, 0));
   UT_ASSERT_EQ_UINT(12, dwDoorStartSeconds);
   UT_ASSERT_EQ_UINT(10, dwDoorLimitSeconds);
   UT_ASSERT_EQ_UINT(0, dwDoorWarningSeconds);
   UT_ASSERT(utt_od_set_door_time_limit(0, 1));
   UT_ASSERT_EQ_UINT(0, dwDoorLimitSeconds);
   UT_ASSERT_EQ_UINT(0, dwDoorWarningSeconds);
   UT_ASSERT_EQ_INT(45, od_control.user_timelimit);
   UT_ASSERT_EQ_INT(5, od_control.od_maxtime_deduction);
   UT_ASSERT_EQ_INT(0, depth);
}

static void requires_active_session(void)
{
   eODLifecycleState = kODLifecycleNeverStarted;
   UT_ASSERT(!utt_od_set_door_time_limit(120, 0));
   UT_ASSERT_EQ_INT(ERR_GENERALFAILURE, od_control.od_error);
   eODLifecycleState = kODLifecycleActive;
   closing = TRUE;
   UT_ASSERT(!utt_od_set_door_time_limit(0, 0));
   closing = FALSE;
   eODLifecycleState = kODLifecycleExitPending;
   UT_ASSERT(!utt_od_set_door_time_limit(0, 0));
   UT_ASSERT_EQ_INT(0, depth);
}

static const UTTestCase ut_cases[] = {
   {"replace and clear", replaces_and_clears},
   {"active session only", requires_active_session}
};
