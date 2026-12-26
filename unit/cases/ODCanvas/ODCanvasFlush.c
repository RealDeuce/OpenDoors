#ifdef __WATCOMC__
void *memcpy(void *dst, const void *src, size_t n);
int memcmp(const void *a, const void *b, size_t n);
#endif
#define UT_CUSTOM_MOCK_memcpy
void *utm_memcpy(void *a,const void *b,size_t n){return memcpy(a,b,n);}
#define UT_CUSTOM_MOCK_od_send
#define UT_CUSTOM_MOCK_ODTerminalOutput
static BOOL fail;
tODSendResult ODCALL utm_od_send(const void *buf,INT n,INT *sent,tODMilliSec wait)
{
   UT_ASSERT(wait==OD_NO_TIMEOUT && n==9);
   *sent=fail ? 4 : n;
   UT_ASSERT(!memcmp((const char *)buf+n-2, "\0338", 2));
   return fail ? OD_SEND_ERROR : OD_SEND_OK;
}
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
BOOL utm_ODTerminalOutput(tODTerminal *t,const char *s,INT n,BOOL utf8)
{
   UT_ASSERT(utf8);
   return !fail;
}
#endif
static void transfer(void)
{
   tODFrameCache a;
   char bytes[11];
   a.flags=OD_CANVAS_REMOTE;
   UT_ASSERT(utt_ODCanvasFlush(&a,NULL,bytes,2));
   UT_ASSERT(!memcmp(bytes+2,"\033[?7h\0338",7));
   fail=TRUE;
   UT_ASSERT(!utt_ODCanvasFlush(&a,NULL,bytes,2));
   a.flags=OD_CANVAS_UTF8;
   UT_ASSERT(!utt_ODCanvasFlush(&a,NULL,bytes,2));
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   fail=FALSE;
   UT_ASSERT(utt_ODCanvasFlush(&a,NULL,bytes,2));
   UT_ASSERT(dwODLocalGeneration==2);
#endif
}
static const UTTestCase ut_cases[]={{"interrupted frame",transfer}};
