#if defined(ODPLAT_NIX)
#define UT_CUSTOM_MOCK_ODTerminalKey
#define UT_CUSTOM_MOCK_ODSessionTimeGet
#define UT_CUSTOM_MOCK_read
#define UT_CUSTOM_MOCK_memmove
#define UT_CUSTOM_MOCK___error
#define UT_CUSTOM_MOCK___errno_location
static int code, bytes, used;
int *utm___error(void){return &code;}
int *utm___errno_location(void){return &code;}
int utm_ODTerminalKey(const BYTE *s,unsigned n,const tODInputDeadline *stamp,DWORD *v,BOOL *ex)
{
   UT_ASSERT(n && stamp->dwSeconds==42);
   *v=OD_KEY_DELETE;
   *ex=TRUE;
   return used;
}
void utm_ODSessionTimeGet(DWORD *s,WORD *ms) {*s=42;*ms=15;}
ssize_t utm_read(int fd,void *buf,size_t len)
{
   UT_ASSERT(len && len <= sizeof(editor.bytes));
   return bytes;
}
void *utm_memmove(void *a,const void *b,size_t n){return memmove(a,b,n);}
#elif defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_GetNumberOfConsoleInputEvents
#define UT_CUSTOM_MOCK_ReadConsoleInputW
static DWORD count;
static BOOL ok, read_ok;
static INPUT_RECORD record;
BOOL WINAPI utm_GetNumberOfConsoleInputEvents(HANDLE h,LPDWORD n)
{
   *n=count;
   return ok;
}
BOOL WINAPI utm_ReadConsoleInputW(HANDLE h,PINPUT_RECORD p,DWORD size,LPDWORD n)
{
   *p=record;
   *n=1;
   return read_ok;
}
#endif
static void poll_keys(void)
{
   DWORD key;
   BOOL ex;
   UT_ASSERT_EQ_INT(-1,utt_od_terminal_poll(NULL,&key,&ex));
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#define POLL() utt_od_terminal_poll(&editor,&key,&ex)
   UT_ASSERT_EQ_INT(-1,POLL());
   editor.active=TRUE;
   UT_ASSERT_EQ_INT(-1,utt_od_terminal_poll(&editor,NULL,&ex));
   UT_ASSERT_EQ_INT(-1,utt_od_terminal_poll(&editor,&key,NULL));
#ifdef ODPLAT_NIX
   bytes=-1;
   code=EIO;
   UT_ASSERT_EQ_INT(-1,POLL());
   code=EINTR;
   UT_ASSERT_EQ_INT(0,POLL());
   bytes=0;
   UT_ASSERT_EQ_INT(0,POLL());
   bytes=3;
   UT_ASSERT_EQ_INT(0,POLL());
   bytes=1;
   UT_ASSERT_EQ_INT(0,POLL());
   editor.count=sizeof(editor.bytes);
   UT_ASSERT_EQ_INT(-1,POLL());
   used=1;
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT_EQ_UINT(sizeof(editor.bytes)-1,editor.count);
   editor.count=4;
   used=2;
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT_EQ_UINT(2,editor.count);
   UT_ASSERT_EQ_INT(1,POLL());
   bytes=used=1;
   UT_ASSERT_EQ_INT(1,POLL());
   editor.bytes[0]=127;
   editor.saved.c_cc[VERASE]=8;
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT(ex && key==OD_KEY_DELETE);
   editor.saved.c_cc[VERASE]=127;
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT(!ex && key==8);
#else
   UT_ASSERT_EQ_INT(-1,POLL());
   ok=TRUE;
   UT_ASSERT_EQ_INT(0,POLL());
   count=1;
   UT_ASSERT_EQ_INT(-1,POLL());
   read_ok=TRUE;
   UT_ASSERT_EQ_INT(0,POLL());
   record.EventType=KEY_EVENT;
   UT_ASSERT_EQ_INT(0,POLL());
   record.Event.KeyEvent.bKeyDown=TRUE;
   record.Event.KeyEvent.wRepeatCount=2;
   record.Event.KeyEvent.wVirtualScanCode=OD_KEY_UP;
   record.Event.KeyEvent.wVirtualKeyCode=VK_UP;
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT(ex && key==OD_KEY_UP);
   UT_ASSERT_EQ_INT(1,POLL());
   record.Event.KeyEvent.wRepeatCount=1;
   record.Event.KeyEvent.wVirtualKeyCode=VK_BACK;
   UT_ASSERT_EQ_INT(1,POLL());
   record.Event.KeyEvent.wVirtualKeyCode=VK_SHIFT;
   UT_ASSERT_EQ_INT(0,POLL());
   record.Event.KeyEvent.uChar.UnicodeChar='A';
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT(!ex && key=='A');
   record.Event.KeyEvent.uChar.UnicodeChar=0xd83d;
   UT_ASSERT_EQ_INT(0,POLL());
   record.Event.KeyEvent.uChar.UnicodeChar=0xde00;
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT_EQ_UINT(0x1f600,key);
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT_EQ_UINT(0xfffd,key);
   record.Event.KeyEvent.uChar.UnicodeChar=0xe001;
   UT_ASSERT_EQ_INT(1,POLL());
   UT_ASSERT_EQ_UINT(0xe001,key);
#endif
#endif
}
static const UTTestCase ut_cases[]={{"nonblocking keyboard",poll_keys}};
