#define UT_CUSTOM_MOCK_ODFileLockTry
#define UT_CUSTOM_MOCK_ODTimerStart
#define UT_CUSTOM_MOCK_ODTimerLeft
static tODFileLock ticket;
static unsigned calls, sleeps, starts;
static tODMilliSec left;
static BOOL fail;
static tODLockError error;
#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_pthread_mutex_lock
#define UT_CUSTOM_MOCK_pthread_mutex_unlock
#define UT_CUSTOM_MOCK_nanosleep
static int depth;
int utm_pthread_mutex_lock(pthread_mutex_t *m) { ++depth; return 0; }
int utm_pthread_mutex_unlock(pthread_mutex_t *m) { --depth; return 0; }
int utm_nanosleep(const struct timespec *delay, struct timespec *remain)
{
   UT_ASSERT_EQ_INT(0,depth);
   UT_ASSERT_EQ_INT(0,delay->tv_sec);
   UT_ASSERT(delay->tv_nsec == (long)(left < 10 ? left : 10)*1000000L);
   ++sleeps;
   return 0;
}
#elif defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_Sleep
void WINAPI utm_Sleep(DWORD ms)
{
   UT_ASSERT_EQ_UINT(left < 10 ? left : 10,ms);
   ++sleeps;
}
#endif
void utm_ODTimerStart(tODTimer *timer,tODMilliSec wait)
{
   ++starts;
   UT_ASSERT_EQ_UINT(25,wait);
}
tODMilliSec utm_ODTimerLeft(tODTimer *timer) { return left; }
tODReserveResult utm_ODFileLockTry(const char *path,BOOL shared,INT strategy,tODFileLock **result,tODLockError *why)
{
#ifdef ODPLAT_NIX
   UT_ASSERT_EQ_INT(1,depth);
#endif
   UT_ASSERT(!strcmp(path,"GAME.LCK"));
   UT_ASSERT(shared);
   if(fail) return OD_RESERVE_ERROR;
   if(!calls++) return OD_RESERVE_PENDING;
   *result = &ticket;
   return OD_RESERVE_ACQUIRED;
}
#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_ODWinLockTry
tODReserveResult utm_ODWinLockTry(const tODPathChar *path, BOOL shared,
   INT strategy, tODFileLock **result, tODLockError *why)
{
   UT_ASSERT(*path=='X' && strategy==OD_LOCK_NATIVE);
   return OD_RESERVE_ERROR;
}
#endif
static void bounds(void)
{
   tODFileLock *p = &ticket;
#ifdef ODPLAT_WIN32
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_ODFileLockWait(NULL,L"X",TRUE,0,OD_LOCK_NATIVE,&p,&error));
#endif
   fail = TRUE;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_ODFileLockWait("GAME.LCK",NULL,TRUE,0,OD_LOCK_PORTABLE,&p,&error));
#ifndef ODPLAT_WIN32
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_ODFileLockWait(NULL,"GAME.LCK",TRUE,0,OD_LOCK_PORTABLE,&p,&error));
#endif
   fail = FALSE;
}
static void waits(void)
{
   tODFileLock *p = NULL;
   calls = 0;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_ODFileLockWait("GAME.LCK",NULL,TRUE,0,OD_LOCK_PORTABLE,&p,&error));
   UT_ASSERT(!p);
   calls = 0;
   left = OD_NO_TIMEOUT;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,utt_ODFileLockWait("GAME.LCK",NULL,TRUE,OD_NO_TIMEOUT,OD_LOCK_PORTABLE,&p,&error));
   UT_ASSERT(p == &ticket);
   UT_ASSERT_EQ_UINT(0,starts);
   calls = 0;
   left = 0;
   p = NULL;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_ODFileLockWait("GAME.LCK",NULL,TRUE,25,OD_LOCK_PORTABLE,&p,&error));
   UT_ASSERT(!p);
   calls = 0;
   left = 4;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,utt_ODFileLockWait("GAME.LCK",NULL,TRUE,25,OD_LOCK_PORTABLE,&p,&error));
   calls = 0;
   left = 20;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,utt_ODFileLockWait("GAME.LCK",NULL,TRUE,25,OD_LOCK_PORTABLE,&p,&error));
   UT_ASSERT_EQ_UINT(3,starts);
#if defined(ODPLAT_WIN32) || defined(ODPLAT_NIX)
   UT_ASSERT_EQ_UINT(3,sleeps);
#endif
}
static const UTTestCase ut_cases[] = {{"validation",bounds},{"deadline",waits}};
