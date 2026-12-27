#define UT_CUSTOM_MOCK_free

static tODFileLock ticket;
static int frees;
#ifndef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_ODReserveRangeUnlock
static int closes, close_result;
static BOOL unlock_ok;

#endif
void utm_free(void *ptr)
{
   UT_ASSERT(ptr == &ticket);
   ++frees;
}
#ifndef ODPLAT_WIN32
BOOL utm_ODReserveRangeUnlock(int fd,long start,long length)
{
   UT_ASSERT_EQ_INT(12,fd);
   UT_ASSERT_EQ_INT(ticket.shared ? 1 : 256,length);
   UT_ASSERT_EQ_INT(ticket.slot,start);
   return unlock_ok;
}
#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_pthread_mutex_lock
#define UT_CUSTOM_MOCK_pthread_mutex_unlock
static int depth;
int utm_pthread_mutex_lock(pthread_mutex_t *m) { ++depth; return 0; }
int utm_pthread_mutex_unlock(pthread_mutex_t *m) { --depth; return 0; }
#endif
#endif
#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_UnlockFile
#define UT_CUSTOM_MOCK_CloseHandle
static BOOL win_ok;
BOOL WINAPI utm_UnlockFile(HANDLE h,DWORD lo,DWORD hi,DWORD len,DWORD upper)
{
   UT_ASSERT(h==(HANDLE)1 && lo==0 && hi==0 && !upper);
   UT_ASSERT_EQ_UINT(ticket.native||ticket.shared ? 1 : 256,len);
   return TRUE;
}
BOOL WINAPI utm_CloseHandle(HANDLE h) {return win_ok;}
#else
#define UT_CUSTOM_MOCK_close
int utm_close(int fd)
{
   UT_ASSERT_EQ_INT(12,fd);
   ++closes;
   return close_result;
}
#endif
static void release(void)
{
#ifdef ODPLAT_NIX
   tODFileLock other;
   fileLocks = &other;
   other.next = &ticket;
   ticket.refs = 2;
   ticket.next = NULL;
   UT_ASSERT(utt_od_unlock_file(&ticket));
   UT_ASSERT_EQ_UINT(1,ticket.refs);
   UT_ASSERT_EQ_INT(0,closes);
   UT_ASSERT_EQ_INT(0,depth);
#endif
   UT_ASSERT(!utt_od_unlock_file(NULL));
#ifndef ODPLAT_WIN32
   ticket.file = 12;
   ticket.shared = TRUE;
   ticket.slot = 5;
   unlock_ok = TRUE;
   UT_ASSERT(utt_od_unlock_file(&ticket));
   UT_ASSERT_EQ_INT(1,frees);
#ifdef ODPLAT_NIX
   UT_ASSERT(!other.next && !depth);
   fileLocks = &ticket;
   ticket.refs = 1;
#endif
   ticket.shared = FALSE;
   ticket.slot = 0;
   unlock_ok = FALSE;
   UT_ASSERT(!utt_od_unlock_file(&ticket));
#ifdef ODPLAT_NIX
   fileLocks = &ticket;
   ticket.refs = 1;
#endif
   unlock_ok = TRUE;
   close_result = -1;
   UT_ASSERT(!utt_od_unlock_file(&ticket));
   UT_ASSERT_EQ_INT(3,closes);
   UT_ASSERT_EQ_INT(3,frees);
#ifdef ODPLAT_NIX
   ticket.native=TRUE; ticket.refs=1;
   fileLocks=&ticket; close_result=0; unlock_ok=FALSE;
   UT_ASSERT(utt_od_unlock_file(&ticket));
#endif
#else
   ticket.handle=(HANDLE)1;
   win_ok=TRUE;
   ticket.shared=FALSE; ticket.native=TRUE;
   UT_ASSERT(utt_od_unlock_file(&ticket));
   ticket.native=FALSE;
   UT_ASSERT(utt_od_unlock_file(&ticket));
   ticket.shared=TRUE; win_ok=FALSE;
   UT_ASSERT(!utt_od_unlock_file(&ticket));
#endif
}
static const UTTestCase ut_cases[] = {{"last reader and errors",release}};
