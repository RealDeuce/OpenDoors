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
static DWORD at;
static WORD ms;
void utm_ODSyncAPIEntry(void)
{
   ++depth;
}

void utm_ODSyncAPIExit(void)
{
   --depth;
}

#define UT_CUSTOM_MOCK_ODDoorSecondsLeft
#define UT_CUSTOM_MOCK_time
#define UT_CUSTOM_MOCK_difftime
static DWORD left;
static BOOL distant;

static DWORD utm_ODDoorSecondsLeft(DWORD now,WORD ms)
{UT_ASSERT(now==100 && ms==850);return left;}
time_t utm_time(time_t *p){UT_ASSERT_NULL(p);return 800;}
double utm_difftime(time_t later,time_t earlier){return distant ? 4294967297.0 : (double)later-earlier;}
void utm_ODSessionTimeGet(DWORD *s, WORD *ms){*s=100;*ms=850;}
static void expect(INT kind,DWORD seconds)
{
   DWORD n=999;
   UT_ASSERT_EQ_INT(kind,utt_od_get_time_budget(&n,&at,&ms));
   UT_ASSERT_EQ_UINT(seconds,n);
   UT_ASSERT(at==100 && ms==850);
   UT_ASSERT_EQ_INT(0,depth);
}
static void exercise(void)
{
   DWORD n;
   eODLifecycleState = kODLifecycleNeverStarted;
   UT_ASSERT_EQ_INT(OD_TIME_ERROR,utt_od_get_time_budget(&n,&at,&ms));
   eODLifecycleState = kODLifecycleActive;
   closing=TRUE;
   UT_ASSERT_EQ_INT(OD_TIME_ERROR,utt_od_get_time_budget(&n,&at,&ms));
   closing=FALSE;
   UT_ASSERT_EQ_INT(OD_TIME_ERROR,utt_od_get_time_budget(NULL,NULL,NULL));
   od_control.user_timelimit=3;
   nNextTimeDeductTime=112;
   expect(OD_TIME_BBS,132);
   od_control.od_maxtime_deduction=10;
   expect(OD_TIME_STARTUP,132);
   od_control.user_timelimit=1;
   nNextTimeDeductTime=90;
   expect(OD_TIME_STARTUP,0);
   nNextTimeDeductTime=112;
   od_control.user_timelimit=0;
   expect(OD_TIME_STARTUP,0);
   od_control.user_timelimit=1;
   bLauncherSession=TRUE;
   bLauncherDeadlineSet=TRUE;
   od_control.od_info_type=DOORDROPINI;
   dwTimeLeft=90;
   expect(OD_TIME_HOST,0);
   dwTimeLeft=112;
   expect(OD_TIME_HOST,12);
   UT_ASSERT_EQ_INT(OD_TIME_HOST,utt_od_get_time_budget(&n,NULL,NULL));
   od_control.od_info_type=BBSDEVDRP;
   nBBSDevDeadline=820;
   expect(OD_TIME_STARTUP,12);
   /* A distant BBSDEV date must not wrap to a one-second deadline. */
   distant=TRUE;
   expect(OD_TIME_STARTUP,12);
   od_control.od_disable=DIS_TIMEOUT;
   expect(OD_TIME_HOST,0xffffffffUL);
   od_control.od_disable=0;
   distant=FALSE;
   nBBSDevDeadline=799;
   expect(OD_TIME_HOST,0);
   nBBSDevDeadline=809;
   expect(OD_TIME_HOST,9);
   dwDoorLimitSeconds=50;
   left=9;
   expect(OD_TIME_HOST,9);
   left=8;
   expect(OD_TIME_DOOR,8);
   dwDoorLimitSeconds=0;
   bAbsoluteDoorLimit=TRUE;
   left=0;
   expect(OD_TIME_DOOR,0);
   bAbsoluteDoorLimit=FALSE;
   bLauncherDeadlineSet=FALSE;
   expect(OD_TIME_STARTUP,12);
   od_control.user_timelimit=32767;
   expect(OD_TIME_UNLIMITED,0);
   dwDoorLimitSeconds=10;
   left=10;
   expect(OD_TIME_DOOR,10);
   dwDoorLimitSeconds=0;
   bLauncherDeadlineSet=TRUE;
   nBBSDevDeadline=810;
   expect(OD_TIME_HOST,10);
   od_control.od_disable=DIS_TIMEOUT;
   expect(OD_TIME_HOST,10);
   od_control.od_disable=0;
   bLauncherSession=FALSE;
   bLauncherDeadlineSet=FALSE;
   expect(OD_TIME_STARTUP,1965972);
   od_control.od_disable=DIS_TIMEOUT;
   expect(OD_TIME_UNLIMITED,0);
   UT_ASSERT_EQ_INT(32767,od_control.user_timelimit);
}
static const UTTestCase ut_cases[] = {{"effective_time",exercise}};
