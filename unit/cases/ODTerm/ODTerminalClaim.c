#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_pthread_mutex_lock
#define UT_CUSTOM_MOCK_pthread_mutex_unlock
static int depth;
int utm_pthread_mutex_lock(pthread_mutex_t *m) { ++depth; return 0; }
int utm_pthread_mutex_unlock(pthread_mutex_t *m) { --depth; return 0; }
#else
#define UT_CUSTOM_MOCK_InterlockedExchange
#define UT_CUSTOM_MOCK__InterlockedExchange
long utm_InterlockedExchange(volatile long *ptr, long v)
{
   long old=*ptr;
   *ptr=v;
   return old;
}
long utm__InterlockedExchange(volatile long *ptr,long v)
{
   return utm_InterlockedExchange(ptr,v);
}
#endif
static void ownership(void)
{
   UT_ASSERT(utt_ODTerminalClaim(TRUE));
   UT_ASSERT(!utt_ODTerminalClaim(TRUE));
   utt_ODTerminalClaim(FALSE);
   UT_ASSERT(utt_ODTerminalClaim(TRUE));
#ifdef ODPLAT_NIX
   UT_ASSERT(!depth);
#endif
}
static const UTTestCase ut_cases[]={{"single owner",ownership}};
