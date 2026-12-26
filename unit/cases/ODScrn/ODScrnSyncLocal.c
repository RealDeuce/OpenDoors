#define UT_CUSTOM_MOCK_od_physical_size
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_memcpy
static WORD w,h;
static BYTE a[20000], b[20000];
static void *next;
static int releases;
BOOL ODCALL utm_od_physical_size(WORD *x, WORD *y)
{
   *x=w; *y=h; return w!=0;
}
void *utm_malloc(size_t bytes) { UT_ASSERT(!next || bytes <= sizeof(a)); return next; }
void utm_free(void *p) { UT_ASSERT(p==a || p==b); ++releases; }
void *utm_memcpy(void *d, const void *s, size_t n)
{
   BYTE *out = d;
   const BYTE *in = s;
   while(n--) *out++ = *in++;
   return d;
}
static void resize(void)
{
   bSessionScreenAvailable=TRUE;
   SessionScreen.pCells=a;
   SessionScreen.nWidth=80; SessionScreen.nRight=79;
   SessionScreen.nHeight=25; SessionScreen.nBottom=24;
   SessionScreen.btAttribute=14;
   a[160]=65;
   utt_ODScrnSyncLocal();
   w=80; h=25;
   utt_ODScrnSyncLocal();
   w=96; h=30;
   SessionScreen.nLeft=3;
   next=b;
   utt_ODScrnSyncLocal();
   UT_ASSERT(SessionScreen.nLeft==3 && !releases);
   SessionScreen.nLeft=0;
   SessionScreen.nTop=1; utt_ODScrnSyncLocal(); SessionScreen.nTop=0;
   SessionScreen.nRight=75; utt_ODScrnSyncLocal(); SessionScreen.nRight=79;
   SessionScreen.nBottom=22; utt_ODScrnSyncLocal(); SessionScreen.nBottom=24;
   w=65535;h=65535; utt_ODScrnSyncLocal();
   w=80;h=26; next=NULL; utt_ODScrnSyncLocal();
   w=96;h=30;
   next=NULL;
   utt_ODScrnSyncLocal();
   UT_ASSERT(!releases);
   next=b;
   utt_ODScrnSyncLocal();
   UT_ASSERT(SessionScreen.nRight==95 && SessionScreen.nBottom==29);
   UT_ASSERT(b[192]==65 && b[190]==' ' && b[191]==14);
   SessionScreen.nCursorColumn=95; SessionScreen.nCursorRow=29;
   w=80;h=24; next=a;
   utt_ODScrnSyncLocal();
   UT_ASSERT(SessionScreen.nCursorColumn==79 && SessionScreen.nCursorRow==23);
   UT_ASSERT(a[160]==65 && releases==2);
   bSessionScreenAvailable=FALSE;
   nODScrnWidth=80; nODScrnHeight=25;
   btRightBoundary=79;btBottomBoundary=24;
   pScrnBuffer=a; w=96; h=30; next=b;
   btLeftBoundary=1; utt_ODScrnSyncLocal(); btLeftBoundary=0;
   btTopBoundary=1; utt_ODScrnSyncLocal(); btTopBoundary=0;
   btRightBoundary=75; utt_ODScrnSyncLocal(); btRightBoundary=79;
   btBottomBoundary=21; utt_ODScrnSyncLocal(); btBottomBoundary=24;
   UT_ASSERT_EQ_UINT(2,releases);
#ifdef ODPLAT_WIN32
   pDisplayBuffer=b;
   utt_ODScrnSyncLocal();
   UT_ASSERT_EQ_UINT(2,releases);
   pDisplayBuffer=NULL;
   btBottomBoundary=22;
   bODExpandedConsole=TRUE; utt_ODScrnSyncLocal();
   UT_ASSERT_EQ_UINT(2,releases);
   bODExpandedConsole=FALSE;
#endif
   utt_ODScrnSyncLocal();
   UT_ASSERT(nODScrnWidth==96 && nODScrnHeight==30 && b[192]==65);
   btCursorColumn=95;btCursorRow=29;
   w=80; h=24; next=a;
   utt_ODScrnSyncLocal();
   UT_ASSERT(btCursorColumn==79 && btCursorRow==23 && releases==4);
   w=72;
   utt_ODScrnSyncLocal();
   UT_ASSERT(btRightBoundary==71);
   w=80;h=25;
   utt_ODScrnSyncLocal();
   UT_ASSERT(btRightBoundary==79 && btBottomBoundary==24);
   w=300;h=300;next=NULL;
   utt_ODScrnSyncLocal();
   UT_ASSERT_EQ_UINT(4,releases);
}
static const UTTestCase ut_cases[]={{"grow, preserve and crop classic buffers",resize}};
