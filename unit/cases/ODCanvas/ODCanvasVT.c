#define UT_CUSTOM_MOCK_CreateConsoleScreenBuffer
#define UT_CUSTOM_MOCK_SetConsoleMode
#define UT_CUSTOM_MOCK_CloseHandle
#define UT_CUSTOM_MOCK_WriteConsoleW
#define UT_CUSTOM_MOCK_ReadConsoleOutputCharacterW
static int fail,step,closed;
HANDLE WINAPI utm_CreateConsoleScreenBuffer(DWORD access,DWORD share,const SECURITY_ATTRIBUTES *sa,DWORD flags,LPVOID data)
{
   return ++step==fail ? INVALID_HANDLE_VALUE : (HANDLE)2;
}
BOOL WINAPI utm_SetConsoleMode(HANDLE h,DWORD m){return ++step!=fail;}
BOOL WINAPI utm_WriteConsoleW(HANDLE h,const void *buf,DWORD len,LPDWORD n,LPVOID r)
{
   *n=len; return ++step!=fail;
}
BOOL WINAPI utm_ReadConsoleOutputCharacterW(HANDLE h,LPWSTR buf,DWORD len,COORD pos,LPDWORD n)
{
   *n=1;
   *buf=fail==5 ? 27 : 'X';
   return ++step!=fail;
}
BOOL WINAPI utm_CloseHandle(HANDLE h){++closed;return TRUE;}
static void probe(void)
{
   for(fail=1;fail<=5;++fail)
   {
      step=closed=0;
      UT_ASSERT(!utt_ODCanvasVT());
      UT_ASSERT_EQ_INT(fail!=1,closed);
   }
   step=0;
   UT_ASSERT(utt_ODCanvasVT());
}
static const UTTestCase ut_cases[]={{"probe actual VT interpretation",probe}};
