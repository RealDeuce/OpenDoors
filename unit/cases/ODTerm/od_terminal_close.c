#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_ODTerminalClaim
static int step,fail,released;
BOOL utm_ODTerminalClaim(BOOL acquire) { ++released; return TRUE; }
#endif
#if defined(ODPLAT_NIX)
#define UT_CUSTOM_MOCK_close
#define UT_CUSTOM_MOCK_tcsetattr
#define UT_CUSTOM_MOCK_ODTerminalWrite
int utm_close(int fd) { return ++step==fail ? -1 : 0; }
int utm_tcsetattr(int fd,int action,const struct termios *m)
{
   UT_ASSERT(m==&editor.saved);
   return ++step==fail ? -1 : 0;
}
BOOL utm_ODTerminalWrite(tODTerminal *t,const char *buf,INT len)
{
   UT_ASSERT(t==&editor && len);
   return ++step!=fail;
}
#elif defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_SetConsoleMode
#define UT_CUSTOM_MOCK_SetConsoleActiveScreenBuffer
#define UT_CUSTOM_MOCK_CloseHandle
BOOL WINAPI utm_SetConsoleMode(HANDLE h,DWORD m)
{
   UT_ASSERT(h==(HANDLE)1 && m==5);
   return ++step!=fail;
}
BOOL WINAPI utm_SetConsoleActiveScreenBuffer(HANDLE h)
{
   UT_ASSERT(h==(HANDLE)2);
   return ++step!=fail;
}
BOOL WINAPI utm_CloseHandle(HANDLE h) {return ++step!=fail;}
#endif
static void restore(void)
{
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   int count=1;
   UT_ASSERT(!utt_od_terminal_close(&editor));
   editor.active=TRUE;
#ifdef ODPLAT_NIX
   editor.fd=-1;
#else
   editor.in=editor.out=editor.saved=INVALID_HANDLE_VALUE;
#endif
   UT_ASSERT(utt_od_terminal_close(&editor));
   for(fail=0;fail<=count;++fail)
   {
      step=0;
      editor.active=editor.restore=TRUE;
#ifdef ODPLAT_NIX
      editor.fd=5;
#else
      editor.in=(HANDLE)1;
      editor.saved=(HANDLE)2;
      editor.out=(HANDLE)3;
      editor.mode=5;
      editor.switched=TRUE;
#endif
      UT_ASSERT(!!utt_od_terminal_close(&editor)==!fail);
      UT_ASSERT(!editor.active);
      if(!fail) count=step;
      UT_ASSERT_EQ_INT(count,step);
   }
   UT_ASSERT_EQ_INT(count+2,released);
#endif
   UT_ASSERT(!utt_od_terminal_close(NULL));
}
static const UTTestCase ut_cases[]={{"restore despite failure",restore}};
