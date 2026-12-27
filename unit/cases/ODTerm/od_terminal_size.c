#if defined(ODPLAT_NIX)
#define UT_CUSTOM_MOCK_ioctl
static BOOL ok;
int utm_ioctl(int fd, unsigned long op,...)
{
   va_list ap;
   struct winsize *size;
   va_start(ap,op);
   size=va_arg(ap,struct winsize *);
   va_end(ap);
   size->ws_col=80;
   size->ws_row=24;
   return ok ? 0 : -1;
}
#elif defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_GetConsoleScreenBufferInfo
static BOOL ok;
BOOL WINAPI utm_GetConsoleScreenBufferInfo(HANDLE h,PCONSOLE_SCREEN_BUFFER_INFO p)
{
   p->srWindow.Left=p->srWindow.Top=2;
   p->srWindow.Right=81;
   p->srWindow.Bottom=25;
   return ok;
}
#endif
static void measure(void)
{
   WORD w,h;
   UT_ASSERT(!utt_od_terminal_size(NULL,&w,&h));
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   UT_ASSERT(!utt_od_terminal_size(&editor,&w,&h));
   editor.active=TRUE;
   UT_ASSERT(!utt_od_terminal_size(&editor,NULL,&h));
   UT_ASSERT(!utt_od_terminal_size(&editor,&w,NULL));
   UT_ASSERT(!utt_od_terminal_size(&editor,&w,&h));
   ok=TRUE;
   UT_ASSERT(utt_od_terminal_size(&editor,&w,&h));
   UT_ASSERT(w==80 && h==24);
#endif
}
static const UTTestCase ut_cases[]={{"editor viewport",measure}};
