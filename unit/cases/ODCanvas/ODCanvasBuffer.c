#define UT_CUSTOM_MOCK_CreateFileW
#define UT_CUSTOM_MOCK_GetConsoleScreenBufferInfo
#define UT_CUSTOM_MOCK_CloseHandle
#define UT_CUSTOM_MOCK_WriteConsoleOutputW
#define UT_CUSTOM_MOCK_ODCanvasProject
#define UT_CUSTOM_MOCK_od_cp437_to_unicode
#define UT_CUSTOM_MOCK_memcmp
static int fail,step,calls;
int utm_memcmp(const void *a,const void *b,size_t n){return memcmp(a,b,n);}
DWORD ODCALL utm_od_cp437_to_unicode(BYTE b){return b;}
void utm_ODCanvasProject(const tODGlyph *g,WORD flags,BOOL last,tODGlyph *out)
{
   UT_ASSERT(!(flags & (OD_CANVAS_INDEXED|OD_CANVAS_WIDE)));
   *out=*g;
}
HANDLE WINAPI utm_CreateFileW(LPCWSTR name,DWORD access,DWORD share,
   LPSECURITY_ATTRIBUTES sa,DWORD creation,DWORD attrs,HANDLE file)
{
   return ++step==fail ? INVALID_HANDLE_VALUE : (HANDLE)1;
}
BOOL WINAPI utm_GetConsoleScreenBufferInfo(HANDLE h,PCONSOLE_SCREEN_BUFFER_INFO p)
{
   p->srWindow.Top=1; p->srWindow.Left=2;
   return ++step!=fail;
}
BOOL WINAPI utm_WriteConsoleOutputW(HANDLE h,const CHAR_INFO *b,COORD size,COORD start,PSMALL_RECT area)
{
   ++calls;
   UT_ASSERT(area->Top==13 && area->Left>=42);
   if(fail==-1) area->Right--;
   return ++step!=fail;
}
BOOL WINAPI utm_CloseHandle(HANDLE h){return fail!=-2;}
static void draw(void)
{
   static tODCanvas c;
   static tODGlyph grid[300],last[300];
   tODFrameCache *a=&c.last[0];
   c.cells=grid; a->cells=last;
   c.columns=a->columns=300;
   a->rows=1; a->left=40; a->top=12;
   grid[0]=blank;
   grid[1].scalar=0x1f640;
   for(fail=-2;fail<=3;++fail)
   {
      step=0;
      UT_ASSERT(!!utt_ODCanvasBuffer(&c,a,TRUE)==!fail);
   }
   fail=calls=0;
   a->flags=OD_CANVAS_UTF8;
   UT_ASSERT(utt_ODCanvasBuffer(&c,a,TRUE));
   UT_ASSERT(calls>1);
   calls=0;
   UT_ASSERT(utt_ODCanvasBuffer(&c,a,FALSE));
   UT_ASSERT(!calls);
   grid[3]=blank;
   UT_ASSERT(utt_ODCanvasBuffer(&c,a,FALSE));
   UT_ASSERT(calls==1);
}
static const UTTestCase ut_cases[]={{"native Windows fallback",draw}};
