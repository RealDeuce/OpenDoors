#define UT_CUSTOM_MOCK_ODFileLockWait
static tODFileLock ticket;
static const tODPathChar name[]={'X',0};
tODReserveResult utm_ODFileLockWait(const char *legacy, const tODPathChar *path,
   BOOL shared,tODMilliSec wait,INT strategy,tODFileLock **p,tODLockError *why)
{
   UT_ASSERT(!legacy && path==name && (strategy==OD_LOCK_PORTABLE || strategy==OD_LOCK_NATIVE));
   UT_ASSERT(shared && wait==12 && !*p && why && !why->code);
   return OD_RESERVE_PENDING;
}
static void bounds(void)
{
   tODFileLock *p=&ticket;
   tODLockError error;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file_ex(name,TRUE,0,0,NULL,NULL));
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file_ex(NULL,TRUE,0,0,&p,&error));
   UT_ASSERT(!p);
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file_ex(name+1,TRUE,0,0,&p,NULL));
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file_ex(name,TRUE,0,2,&p,NULL));
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_od_lock_file_ex(name,TRUE,12,OD_LOCK_PORTABLE,&p,&error));
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_od_lock_file_ex(name,TRUE,12,OD_LOCK_PORTABLE,&p,NULL));
#if defined(ODPLAT_DOS) || defined(ODPLAT_DOS32)
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_od_lock_file_ex(name,TRUE,12,OD_LOCK_NATIVE,&p,NULL));
#else
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_od_lock_file_ex(name,TRUE,12,OD_LOCK_NATIVE,&p,NULL));
#endif
}
static const UTTestCase ut_cases[]={{"native path",bounds}};
