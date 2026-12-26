#define UT_CUSTOM_MOCK_od_terminal_size
#define UT_CUSTOM_MOCK_od_physical_size
#define UT_CUSTOM_MOCK_od_get_geometry
#define UT_CUSTOM_MOCK_od_screen_generation
#define UT_CUSTOM_MOCK_ODCanvasDraw
static BOOL sized,full,fail;
static WORD width=80,height=24;
static DWORD generation;
static tODCanvas c;
static tODTerminal *term=(tODTerminal *)&c;
BOOL ODCALL utm_od_terminal_size(tODTerminal *t,WORD *w,WORD *h)
{
   *w=width;*h=height;return sized;
}
BOOL ODCALL utm_od_physical_size(WORD *w,WORD *h)
{
   *w=width;*h=height;return sized;
}
BOOL ODCALL utm_od_get_geometry(tODGeometry *g)
{
   g->columns=132;g->rows=50;return sized;
}
DWORD ODCALL utm_od_screen_generation(BOOL remote){return generation;}
BOOL utm_ODCanvasDraw(tODCanvas *p,tODFrameCache *a,tODTerminal *t,BOOL force)
{
   full=force;
   return !fail;
}
static void present(void)
{
   c.columns=100; c.rows=30;
#define PRESENT(t,f) utt_od_canvas_present(&c,t,f)
   UT_ASSERT(!utt_od_canvas_present(NULL,NULL,0));
   UT_ASSERT(!PRESENT(NULL,16));
   UT_ASSERT(!PRESENT(NULL,OD_CANVAS_WIDE));
   UT_ASSERT(!PRESENT(term,OD_CANVAS_REMOTE));
   UT_ASSERT(!PRESENT(term,0));
   sized=TRUE;
   UT_ASSERT(PRESENT(term,OD_CANVAS_UTF8|OD_CANVAS_WIDE));
   UT_ASSERT(full && c.last[0].columns==80 && c.last[0].rows==24);
   UT_ASSERT(PRESENT(term,0) && full);
   UT_ASSERT(PRESENT(term,0) && !full);
   ++generation;
   UT_ASSERT(PRESENT(term,0) && full);
   ++height;
   UT_ASSERT(PRESENT(term,0) && full);
   ++width;
   UT_ASSERT(PRESENT(term,0) && full);
   fail=TRUE;
   UT_ASSERT(!PRESENT(term,0));
   fail=FALSE;
   UT_ASSERT(PRESENT(term,0) && full);
   UT_ASSERT(!PRESENT(NULL,0));
   eODLifecycleState=kODLifecycleActive;
   od_control.od_silent_mode=TRUE;
   UT_ASSERT(!PRESENT(NULL,0));
   od_control.od_silent_mode=FALSE;
   sized=FALSE;
   UT_ASSERT(!PRESENT(NULL,0));
   sized=TRUE;
   UT_ASSERT(PRESENT(NULL,0));
   UT_ASSERT(!PRESENT(NULL,OD_CANVAS_REMOTE));
   od_control.user_ansi=TRUE;
   sized=FALSE;
   UT_ASSERT(!PRESENT(NULL,OD_CANVAS_REMOTE));
   sized=TRUE;
   UT_ASSERT(PRESENT(NULL,OD_CANVAS_REMOTE) && full);
   UT_ASSERT(c.last[1].columns==100 && c.last[1].rows==30);
   UT_ASSERT(PRESENT(NULL,0) && !full);
}
static const UTTestCase ut_cases[]={{"projection and invalidation",present}};
