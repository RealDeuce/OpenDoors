#define UT_CUSTOM_MOCK_ODInitReadDoorDrop
#define UT_CUSTOM_MOCK_ODInitReadBBSDevDropFile
#define UT_CUSTOM_MOCK_ODApplyDoor32
static unsigned calls;
BOOL utm_ODInitReadDoorDrop(char *p, tODLaunch *l) { UT_ASSERT(!p); calls |= 1; return calls == 1; }
BOOL utm_ODInitReadBBSDevDropFile(const char *p, tODLaunch *l) { UT_ASSERT(!p); calls |= 2; return TRUE; }
static void utm_ODApplyDoor32(const tODTextRecord *t) { calls |= 4; }
static void apply(void)
{
   static tODLaunch launch;
   launch.info.format = DOORDROPINI;
   UT_ASSERT(utt_ODApplyLaunch(&launch));
   UT_ASSERT_EQ_INT(DOORDROPINI, od_control.od_info_type);
   launch.info.format = BBSDEVDRP;
   UT_ASSERT(utt_ODApplyLaunch(&launch));
   launch.info.format = DOORDROPINI;
   UT_ASSERT(!utt_ODApplyLaunch(&launch));
   launch.info.format = DOOR32SYS;
   UT_ASSERT(utt_ODApplyLaunch(&launch));
   UT_ASSERT_EQ_UINT(7, calls);
}
static const UTTestCase ut_cases[] = {{"no reopen", apply}};
