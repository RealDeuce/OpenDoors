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
void utm_ODSyncAPIEntry(void)
{
   ++depth;
}

void utm_ODSyncAPIExit(void)
{
   --depth;
}

#define UT_CUSTOM_MOCK_od_kernel
static int calls;
void ODCALL utm_od_kernel(void) { ++calls; }
void utm_ODSessionTimeGet(DWORD *s,WORD *ms) { *s=3; *ms=215; }
static void exercise(void)
{
   eODLifecycleState = kODLifecycleNeverStarted;
   UT_ASSERT(!utt_od_set_door_deadline(10,0,1));
   eODLifecycleState = kODLifecycleActive;
   closing = TRUE;
   UT_ASSERT(!utt_od_set_door_deadline(10,0,1));
   closing = FALSE;
   UT_ASSERT(!utt_od_set_door_deadline(10,1000,1));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   UT_ASSERT(utt_od_set_door_deadline(301,0,300));
   UT_ASSERT(bAbsoluteDoorLimit);
   UT_ASSERT_EQ_UINT(301,dwDoorLimitSeconds);
   UT_ASSERT_EQ_UINT(300,dwDoorWarningSeconds);
   UT_ASSERT(utt_od_set_door_deadline(3,216,0));
   UT_ASSERT_EQ_UINT(216,wDoorStartMillis);
   UT_ASSERT_EQ_UINT(0,calls);
   UT_ASSERT(utt_od_set_door_deadline(3,215,0));
   UT_ASSERT(utt_od_set_door_deadline(0,0,0));
   UT_ASSERT_EQ_UINT(2,calls);
   UT_ASSERT_EQ_INT(0,depth);
}
static const UTTestCase ut_cases[] = {{"set_door_deadline",exercise}};
