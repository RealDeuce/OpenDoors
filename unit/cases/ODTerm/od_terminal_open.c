#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_memset
void *utm_memset(void *p, int value, size_t size)
{
   UT_ASSERT(p==&editor && !value && size==sizeof(editor));
   return memset(p,value,size);
}
#define UT_CUSTOM_MOCK_ODTerminalClaim
#define UT_CUSTOM_MOCK_od_terminal_close
static BOOL busy;
static int step, fail, closed;
BOOL utm_ODTerminalClaim(BOOL acquire) { return !busy; }
BOOL ODCALL utm_od_terminal_close(tODTerminal *t)
{
   UT_ASSERT(t==&editor);
   ++closed;
   return TRUE;
}
#endif
#if defined(ODPLAT_NIX)
#define UT_CUSTOM_MOCK_open
#define UT_CUSTOM_MOCK_tcgetattr
#define UT_CUSTOM_MOCK_tcsetattr
#define UT_CUSTOM_MOCK_ODTerminalWrite
int utm_open(const char *name,int flags,...)
{
   UT_ASSERT(!strcmp(name,"/dev/tty") && (flags&O_CLOEXEC));
   return ++step==fail ? -1 : 4;
}
int utm_tcgetattr(int fd,struct termios *m)
{
   memset(m,0xff,sizeof(*m));
   return ++step==fail ? -1 : 0;
}
int utm_tcsetattr(int fd,int action,const struct termios *m)
{
   UT_ASSERT(!m->c_lflag && !m->c_cc[VMIN] && !m->c_cc[VTIME]);
   return ++step==fail ? -1 : 0;
}
BOOL utm_ODTerminalWrite(tODTerminal *t, const char *buf, INT len)
{
   UT_ASSERT(t==&editor && len && t->restore);
   return ++step!=fail;
}
#elif defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_CreateFileW
#define UT_CUSTOM_MOCK_CreateConsoleScreenBuffer
#define UT_CUSTOM_MOCK_GetConsoleMode
#define UT_CUSTOM_MOCK_SetConsoleMode
#define UT_CUSTOM_MOCK_SetConsoleActiveScreenBuffer
HANDLE WINAPI utm_CreateFileW(LPCWSTR name,DWORD access,DWORD share,
   LPSECURITY_ATTRIBUTES sa,DWORD creation,DWORD attrs,HANDLE file)
{
   return ++step==fail ? INVALID_HANDLE_VALUE : (HANDLE)(DWORD_PTR)step;
}
HANDLE WINAPI utm_CreateConsoleScreenBuffer(DWORD access,DWORD share,
    const SECURITY_ATTRIBUTES *sa,DWORD flags,LPVOID data)
{
   return ++step==fail ? INVALID_HANDLE_VALUE : (HANDLE)3;
}
BOOL WINAPI utm_GetConsoleMode(HANDLE h,LPDWORD m)
{
   *m=0xff;
   return ++step!=fail;
}
BOOL WINAPI utm_SetConsoleMode(HANDLE h,DWORD mode) {return ++step!=fail;}
BOOL WINAPI utm_SetConsoleActiveScreenBuffer(HANDLE h) {return ++step!=fail;}
#endif
static void acquire(void)
{
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   int count;
   busy=TRUE;
   UT_ASSERT(!utt_od_terminal_open());
   busy=FALSE;
   UT_ASSERT(utt_od_terminal_open()==&editor);
   count=step;
   for(fail=1;fail<=count;++fail)
   {
      step=0;
      UT_ASSERT(!utt_od_terminal_open());
      UT_ASSERT_EQ_INT(fail,closed);
   }
#else
   UT_ASSERT(!utt_od_terminal_open());
#endif
}
static const UTTestCase ut_cases[]={{"rollback per setup step",acquire}};
