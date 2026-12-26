static BOOL ok;
static WORD width, height;
#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_ioctl
int utm_ioctl(int fd, unsigned long request, ...)
{
   va_list args;
   struct winsize *w;
   va_start(args, request);
   w = va_arg(args, struct winsize *);
   va_end(args);
   UT_ASSERT_EQ_INT(STDOUT_FILENO, fd);
   UT_ASSERT(request == TIOCGWINSZ);
   w->ws_col = width;
   w->ws_row = height;
   return ok ? 0 : -1;
}
#else
#define UT_CUSTOM_MOCK_GetStdHandle
#define UT_CUSTOM_MOCK_GetConsoleScreenBufferInfo
HANDLE WINAPI utm_GetStdHandle(DWORD handle)
{
   UT_ASSERT(handle == STD_OUTPUT_HANDLE);
   return (HANDLE)1;
}
BOOL WINAPI utm_GetConsoleScreenBufferInfo(HANDLE h, PCONSOLE_SCREEN_BUFFER_INFO info)
{
   UT_ASSERT(h == (HANDLE)1);
   info->srWindow.Left = 1;
   info->srWindow.Top = 2;
   info->srWindow.Right = width;
   info->srWindow.Bottom = height + 1;
   return ok;
}
#endif
static void probe(void)
{
   WORD c, r;
   UT_ASSERT(!utt_ODDetectGeometry(&c,&r));
   ok = TRUE;
   UT_ASSERT(!utt_ODDetectGeometry(&c,&r));
   width = 111;
   UT_ASSERT(!utt_ODDetectGeometry(&c,&r));
   height = 32;
   UT_ASSERT(utt_ODDetectGeometry(&c,&r));
   UT_ASSERT_EQ_INT(111,c);
   UT_ASSERT_EQ_INT(32,r);
}
static const UTTestCase ut_cases[] = {{"console query", probe}};
