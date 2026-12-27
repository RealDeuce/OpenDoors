#if defined(__WATCOMC__)
#define UT_CUSTOM_MOCK___get_errno_ptr
static int ut_errno;
int *utm___get_errno_ptr(void) { return &ut_errno; }
#elif defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK__errno
static int ut_errno;
int *utm__errno(void) { return &ut_errno; }
#endif
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_ODFileLockRange
static tODFileLock ticket;
static int fd, closed, freed;
static BOOL no_memory;
static tODReserveResult outcome;

void *utm_malloc(size_t size)
{
   UT_ASSERT_EQ_UINT(sizeof(ticket),size);
   return no_memory ? NULL : &ticket;
}
void utm_free(void *p)
{
   UT_ASSERT(p == &ticket);
   ++freed;
}
tODReserveResult utm_ODFileLockRange(tODFileLock *p)
{
   UT_ASSERT_EQ_INT(fd,p->file);
   return outcome;
}

#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_fstatat
#define UT_CUSTOM_MOCK_fstat
#define UT_CUSTOM_MOCK___error
#define UT_CUSTOM_MOCK___errno_location
static int stat_error, fd_error;
int *utm___error(void) { return &stat_error; }
int *utm___errno_location(void) { return &stat_error; }
int utm_fstatat(int dir, const char *path, struct stat *info, int flags)
{
   info->st_dev = 1;
   info->st_ino = 12;
   return stat_error ? -1 : 0;
}
int utm_fstat(int file, struct stat *info)
{
   info->st_dev = 1;
   info->st_ino = 12;
   return fd_error;
}
#endif

#if defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK__sopen
#define UT_CUSTOM_MOCK__close
int utm__sopen(const char *path,int flags,int share,...)
#elif defined(ODPLAT_NIX) || defined(__TURBOC__)
#define UT_CUSTOM_MOCK_open
#define UT_CUSTOM_MOCK_close
int utm_open(const char *path,int flags,...)
#else
#define UT_CUSTOM_MOCK_sopen
#define UT_CUSTOM_MOCK_close
int utm_sopen(const char *path,int flags,int share,...)
#endif
{
   UT_ASSERT(!strcmp(path,"game.lck"));
   UT_ASSERT((flags & O_CREAT) && (flags & O_RDWR));
#if defined(ODPLAT_NIX)
   UT_ASSERT(flags & O_CLOEXEC);
#elif defined(ODPLAT_WIN32)
   UT_ASSERT(flags & _O_NOINHERIT);
#endif
   return fd;
}
#ifdef ODPLAT_WIN32
int utm__close(int file)
#else
int utm_close(int file)
#endif
{
   UT_ASSERT_EQ_INT(fd,file);
   ++closed;
   return 0;
}

static tODLockError error;
#define TRY(s) utt_ODFileLockTry("game.lck",s,OD_LOCK_PORTABLE,&p,&error)
#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_flock
static int lock_failure;
int utm_flock(int file, int mode)
{
   UT_ASSERT(file==fd && (mode & LOCK_NB));
   stat_error=lock_failure;
   return lock_failure ? -1 : 0;
}
static void native(void)
{
   tODFileLock *p=NULL;
   fd=10;
   fileLocks=NULL;
   lock_failure=EWOULDBLOCK;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_ODFileLockTry("game.lck",TRUE,OD_LOCK_NATIVE,&p,&error));
   lock_failure=EIO;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_ODFileLockTry("game.lck",FALSE,OD_LOCK_NATIVE,&p,&error));
   UT_ASSERT(error.code==EIO && !strcmp(error.operation,"flock"));
   lock_failure=0;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,utt_ODFileLockTry("game.lck",FALSE,OD_LOCK_NATIVE,&p,&error));
   UT_ASSERT(ticket.native);
   fileLocks=NULL;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,utt_ODFileLockTry("game.lck",FALSE,OD_LOCK_NATIVE,&p,&error));
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE));
   UT_ASSERT_EQ_UINT(EINVAL,error.code);
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_ODFileLockTry("game.lck",TRUE,OD_LOCK_NATIVE,&p,&error));
   fileLocks=NULL;
}
#endif
static void failures(void)
{
   tODFileLock *p = NULL;
   no_memory = TRUE;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(FALSE));
   no_memory = FALSE;
   fd = -1;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(FALSE));
   UT_ASSERT_EQ_INT(1,freed);
   fd = 8;
#ifdef ODPLAT_NIX
   fd_error = -1;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(FALSE));
   fd_error = 0;
   closed = 0;
#endif
   outcome = OD_RESERVE_ERROR;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(FALSE));
   closed=0;
   outcome = OD_RESERVE_PENDING;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,TRY(FALSE));
   UT_ASSERT_EQ_INT(1,closed);
   UT_ASSERT(!p);
}
static void acquire(void)
{
   tODFileLock *p = NULL;
#ifdef ODPLAT_NIX
   tODFileLock other;
   fileLocks = NULL;
#endif
   fd = 9;
   outcome = OD_RESERVE_ACQUIRED;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,TRY(TRUE));
   UT_ASSERT(p == &ticket && p->shared);
#ifdef ODPLAT_NIX
   UT_ASSERT(fileLocks == &ticket);
   UT_ASSERT_EQ_UINT(1,ticket.refs);
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,TRY(FALSE));
   ticket.shared = FALSE;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,TRY(TRUE));
   ticket.shared = TRUE;
   ticket.refs = UINT_MAX;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE));
   ticket.refs = 1;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,TRY(TRUE));
   UT_ASSERT_EQ_UINT(2,ticket.refs);
   stat_error = EACCES;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE));
   stat_error = ENOENT;
   no_memory = TRUE;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE));
   stat_error = 0;
   other.device = 1;
   other.inode = 10;
   other.next = NULL;
   fileLocks = &other;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,TRY(TRUE));
   other.device = 3;
   no_memory = FALSE;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,TRY(FALSE));
   UT_ASSERT(p->next == &other);
   fileLocks = NULL;
#endif
}
static const UTTestCase ut_cases[] = {{"open errors",failures},{"acquire",acquire}
#ifdef ODPLAT_NIX
   ,{"native",native}
#endif
};
