#define UT_CUSTOM_MOCK_ODReadInput
#define UT_CUSTOM_MOCK_ODSyncAPIEntry
#define UT_CUSTOM_MOCK_ODSyncAPIExit
#define UT_CUSTOM_MOCK_od_init
static unsigned depth;
static BOOL found, init_ok;
void ODCALL utm_od_init(void) { bODInitialized = init_ok; }
void utm_ODSyncAPIEntry(void) { ++depth; }
void utm_ODSyncAPIExit(void) { --depth; }
BOOL utm_ODReadInput(tODInputEvent *event, tODMilliSec wait, WORD flags,
   const tODInputDeadline *limit, BOOL literal)
{
   UT_ASSERT_EQ_INT(1,depth);
   UT_ASSERT(!wait && !limit && !literal && event);
   UT_ASSERT_EQ_UINT(GETIN_RAWCTRL | OD_INCREMENTAL,flags);
   odInputArrival.dwSeconds = 42;
   odInputArrival.wMilliseconds = 123;
   return found;
}
static void poll(void)
{
   tODInputEvent event;
   DWORD seconds = 0;
   WORD ms = 0;
   eODLifecycleState = kODLifecycleActive;
   UT_ASSERT(!utt_od_poll_input(&event,GETIN_RAWCTRL,&seconds,&ms));
   init_ok = TRUE;
   UT_ASSERT(!utt_od_poll_input(&event,GETIN_RAWCTRL,&seconds,&ms));
   UT_ASSERT(!seconds && !ms && !depth);
   found = TRUE;
   UT_ASSERT(utt_od_poll_input(&event,GETIN_RAWCTRL,&seconds,&ms));
   UT_ASSERT(seconds==42 && ms==123 && !depth);
   UT_ASSERT(utt_od_poll_input(&event,GETIN_RAWCTRL,NULL,NULL));
   eODLifecycleState = kODLifecycleTerminal;
   UT_ASSERT(!utt_od_poll_input(&event,GETIN_RAWCTRL,&seconds,&ms));
}
static const UTTestCase ut_cases[] = {{"incremental read and stamp", poll}};
