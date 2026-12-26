#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_CreateFileW
#define UT_CUSTOM_MOCK_LockFileEx
#define UT_CUSTOM_MOCK_GetLastError
#define UT_CUSTOM_MOCK_CloseHandle
static tODFileLock ticket;
static BOOL memory,open_ok;
static DWORD code,slot,mode,count;
void *utm_malloc(size_t size) {return memory ? &ticket : NULL;}
void utm_free(void *p) {UT_ASSERT(p==&ticket);}
HANDLE WINAPI utm_CreateFileW(LPCWSTR name,DWORD access,DWORD share,
   LPSECURITY_ATTRIBUTES security,DWORD creation,DWORD attrs,HANDLE template_file)
{
   UT_ASSERT(!security && *name=='X' && creation==OPEN_ALWAYS);
   return open_ok ? (HANDLE)1 : INVALID_HANDLE_VALUE;
}
BOOL WINAPI utm_LockFileEx(HANDLE h,DWORD flags,DWORD reserved,DWORD len,DWORD high,LPOVERLAPPED off)
{
   UT_ASSERT(h==(HANDLE)1 && (flags & LOCKFILE_FAIL_IMMEDIATELY));
   mode=flags; count=len;
   return off->Offset==slot;
}
DWORD WINAPI utm_GetLastError(void) {return code;}
BOOL WINAPI utm_CloseHandle(HANDLE h) {return TRUE;}
static void acquire(void)
{
   tODFileLock *p=NULL;
   tODLockError e;
#define TRY(s,m) utt_ODWinLockTry(L"X",s,m,&p,&e)
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE,OD_LOCK_NATIVE));
   memory=TRUE;
   code=ERROR_ACCESS_DENIED;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE,OD_LOCK_NATIVE));
   UT_ASSERT(e.code==code && !strcmp(e.operation,"open"));
   open_ok=TRUE;
   slot=0;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,TRY(TRUE,OD_LOCK_NATIVE));
   UT_ASSERT(count==1 && !(mode&LOCKFILE_EXCLUSIVE_LOCK));
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,TRY(FALSE,OD_LOCK_NATIVE));
   UT_ASSERT(count==1 && (mode&LOCKFILE_EXCLUSIVE_LOCK));
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,TRY(FALSE,OD_LOCK_PORTABLE));
   UT_ASSERT_EQ_UINT(256,count);
   slot=1;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE,OD_LOCK_PORTABLE));
   code=ERROR_LOCK_VIOLATION;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,TRY(TRUE,OD_LOCK_NATIVE));
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,TRY(TRUE,OD_LOCK_PORTABLE));
   UT_ASSERT(ticket.slot==1 && (mode&LOCKFILE_EXCLUSIVE_LOCK));
   slot=256;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,TRY(TRUE,OD_LOCK_PORTABLE));
}
static const UTTestCase ut_cases[]={{"wide paths and Windows byte ranges",acquire}};
