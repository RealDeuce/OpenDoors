#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_fflush
#define UT_CUSTOM_MOCK_ODTerminalWrite
static BOOL fail;
int utm_fflush(FILE *stream){return fail ? -1 : 0;}
BOOL utm_ODTerminalWrite(tODTerminal *t,const char *buf,INT n)
{
   UT_ASSERT(t==&editor || t->fd==STDOUT_FILENO);
   return TRUE;
}
#else
#define UT_CUSTOM_MOCK_CreateFileW
#define UT_CUSTOM_MOCK_CloseHandle
#define UT_CUSTOM_MOCK_SetConsoleMode
#define UT_CUSTOM_MOCK_GetConsoleMode
#define UT_CUSTOM_MOCK_MultiByteToWideChar
#define UT_CUSTOM_MOCK_WriteConsoleW
static int fail,step,restored,closed;
HANDLE WINAPI utm_CreateFileW(LPCWSTR name,DWORD access,DWORD share,
   LPSECURITY_ATTRIBUTES sa,DWORD creation,DWORD attrs,HANDLE file)
{
   return ++step==fail ? INVALID_HANDLE_VALUE : (HANDLE)5;
}
BOOL WINAPI utm_CloseHandle(HANDLE h) {++closed; return ++step!=fail;}
BOOL WINAPI utm_GetConsoleMode(HANDLE h,LPDWORD m){*m=64; return ++step!=fail;}
BOOL WINAPI utm_SetConsoleMode(HANDLE h,DWORD m){if(m==64) ++restored; return ++step!=fail;}
int WINAPI utm_MultiByteToWideChar(UINT cp,DWORD flags,LPCCH bytes,int size,LPWSTR out,int length)
{
   UT_ASSERT(cp==CP_UTF8 || cp==437);
   return ++step==fail ? 0 : 2;
}
BOOL WINAPI utm_WriteConsoleW(HANDLE h,const void *buf,DWORD len,LPDWORD n,LPVOID r)
{
   *n=fail==-1 ? 0 : 1;
   return ++step!=fail;
}
#endif
static void output(void)
{
#ifdef ODPLAT_NIX
   UT_ASSERT(utt_ODTerminalOutput(NULL,"ok",2,TRUE));
   fail=TRUE;
   UT_ASSERT(!utt_ODTerminalOutput(NULL,"ok",2,FALSE));
   UT_ASSERT(utt_ODTerminalOutput(&editor,"ok",2,TRUE));
#else
   int total;
   UT_ASSERT(utt_ODTerminalOutput(NULL,"ok",2,TRUE));
   total=step;
   UT_ASSERT(closed==1 && restored==1);
   for(fail=1;fail<=total;++fail)
   {
      step=closed=restored=0;
      UT_ASSERT(!utt_ODTerminalOutput(NULL,"ok",2,TRUE));
      UT_ASSERT_EQ_INT(fail!=1,closed);
   }
   fail=-1;
   UT_ASSERT(!utt_ODTerminalOutput(&editor,"ok",2,FALSE));
   step=closed=0;
   fail=0;
   UT_ASSERT(utt_ODTerminalOutput(&editor,"ok",2,FALSE));
   UT_ASSERT(!closed);
#endif
}
static const UTTestCase ut_cases[]={{"console output and mode restoration",output}};
