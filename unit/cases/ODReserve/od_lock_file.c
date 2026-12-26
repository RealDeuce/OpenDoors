#define UT_CUSTOM_MOCK_ODFileLockWait
static tODFileLock ticket;
tODReserveResult utm_ODFileLockWait(const char *legacy, const tODPathChar *path,
   BOOL shared,tODMilliSec wait,INT strategy,tODFileLock **p,tODLockError *why)
{
   UT_ASSERT(!strcmp(legacy,"X") && !path && strategy==OD_LOCK_PORTABLE);
   UT_ASSERT(shared && wait==12 && !*p && why);
   return OD_RESERVE_PENDING;
}
static void bounds(void)
{
   tODFileLock *p=&ticket;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file("x",TRUE,0,NULL));
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file(NULL,TRUE,0,&p));
   UT_ASSERT(!p);
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file("",TRUE,0,&p));
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_od_lock_file("X",TRUE,12,&p));
}
static const UTTestCase ut_cases[]={{"legacy path",bounds}};
