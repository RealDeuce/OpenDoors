#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_ODCanvasVT
#define UT_CUSTOM_MOCK_ODCanvasBuffer
static BOOL vt;
BOOL utm_ODCanvasVT(void){return vt;}
BOOL utm_ODCanvasBuffer(tODCanvas *p,tODFrameCache *a,BOOL full){return FALSE;}
#endif
#ifdef __WATCOMC__
void *memcpy(void *dst, const void *src, size_t n);
int memcmp(const void *a, const void *b, size_t n);
#endif
#define UT_CUSTOM_MOCK_ODCanvasProject
#define UT_CUSTOM_MOCK_ODCanvasEncode
#define UT_CUSTOM_MOCK_ODCanvasFlush
#define UT_CUSTOM_MOCK_memcmp
#define UT_CUSTOM_MOCK_sprintf
#define UT_CUSTOM_MOCK_memcpy
#include <stdarg.h>
static int calls,fail;
static char trace[600];
int utm_memcmp(const void *a,const void *b,size_t n){return memcmp(a,b,n);}
void *utm_memcpy(void *a,const void *b,size_t n){return memcpy(a,b,n);}
int utm_sprintf(char *s,const char *fmt,...)
{
   int n;
   va_list ap;
   va_start(ap,fmt);
   n=vsprintf(s,fmt,ap);
   va_end(ap);
   return n;
}
void utm_ODCanvasProject(const tODGlyph *g,WORD flags,BOOL edge,tODGlyph *out){*out=*g;}
INT utm_ODCanvasEncode(char *p,DWORD ch,BOOL utf8){*p=(char)ch;return 1;}
BOOL utm_ODCanvasFlush(tODFrameCache *a,tODTerminal *t,char *s,INT n)
{
   UT_ASSERT(n>7 && n<512);
   memcpy(trace,s,n);
   trace[n]=0;
   return ++calls!=fail;
}
static void draw(void)
{
   static tODGlyph grid[600], history[600];
   static tODCanvas c;
   tODFrameCache *a=&c.last[0];
   int i;
   c.cells=grid;
   a->cells=history;
   for(i=0;i<600;++i){grid[i]=blank;grid[i].scalar='a';}
   c.columns=a->columns=5; a->rows=1;
   grid[2].attribute=14;
   grid[3].attribute=128;
   grid[3].width=2;grid[4].width=0;
#define DRAW(force) utt_ODCanvasDraw(&c,a,NULL,force)
#ifdef ODPLAT_WIN32
   UT_ASSERT(!DRAW(TRUE));
   a->flags=OD_CANVAS_REMOTE;
   UT_ASSERT(DRAW(TRUE));
   calls=0;
   a->flags=0;
   a->backend=0;
   vt=TRUE;
#endif
   UT_ASSERT(DRAW(TRUE));
   UT_ASSERT(strstr(trace,"aa") && strstr(trace,"[0;93;40m"));
   UT_ASSERT(DRAW(FALSE));
   UT_ASSERT_EQ_INT(1,calls);
   a->left=40; a->top=12;
   grid[1].foreground=4; grid[2].background=2;
   a->flags=OD_CANVAS_INDEXED;
   UT_ASSERT(DRAW(FALSE));
   UT_ASSERT(strstr(trace,"[13;42H") && strstr(trace,"38;5;4;48;5;0m"));
   grid[0].background=5;
   grid[2].foreground=6;
   fail=calls+1;
   UT_ASSERT(!DRAW(FALSE));
   fail=calls+1;
   c.columns=a->columns=600;
   UT_ASSERT(!DRAW(TRUE));
   UT_ASSERT(DRAW(TRUE));
   a->columns=1; a->rows=2; c.columns=4;
   UT_ASSERT(DRAW(TRUE));
}
static const UTTestCase ut_cases[]={{"coalescing and interrupted batches",draw}};
