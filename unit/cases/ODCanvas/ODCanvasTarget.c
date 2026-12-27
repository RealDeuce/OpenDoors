#define UT_CUSTOM_MOCK_od_terminal_size
#define UT_CUSTOM_MOCK_od_physical_size
#define UT_CUSTOM_MOCK_od_get_geometry
static BOOL sized;
static WORD test_width=80,test_height=24;
static tODCanvas c;
static tODTerminal *term=(tODTerminal *)&c;
BOOL ODCALL utm_od_terminal_size(tODTerminal *t,WORD *w,WORD *h)
{
   *w=test_width;*h=test_height;return sized;
}
BOOL ODCALL utm_od_physical_size(WORD *w,WORD *h)
{
   *w=test_width;*h=test_height;return sized;
}
BOOL ODCALL utm_od_get_geometry(tODGeometry *g)
{
   g->columns=132;g->rows=50;return sized;
}
#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_ODCanvasVT
static int probes;
static BOOL vt;
BOOL utm_ODCanvasVT(void){++probes;return vt;}
#endif
static void target(void)
{
   WORD w,h;
   WORD mode=OD_CANVAS_UTF8|OD_CANVAS_WIDE|OD_CANVAS_INDEXED;
#define CAPS(t,f) utt_ODCanvasTarget(&c,t,f,&w,&h)
   UT_ASSERT(!utt_ODCanvasTarget(NULL,NULL,0,&w,&h));
   UT_ASSERT(!CAPS(NULL,16));
   UT_ASSERT(!CAPS(NULL,OD_CANVAS_WIDE));
   UT_ASSERT(!CAPS(term,OD_CANVAS_REMOTE));
   UT_ASSERT(!CAPS(term,0));
   sized=TRUE;
#ifdef ODPLAT_WIN32
   UT_ASSERT_EQ_INT(OD_CANVAS_AVAILABLE|OD_CANVAS_BMP_ONLY,CAPS(term,mode));
   UT_ASSERT_EQ_INT(OD_CANVAS_AVAILABLE,CAPS(term,OD_CANVAS_INDEXED));
   UT_ASSERT_EQ_INT(1,probes);
   c.last[0].backend=0;
   vt=TRUE;
#endif
   UT_ASSERT_EQ_INT(OD_CANVAS_AVAILABLE|mode,CAPS(term,mode));
   UT_ASSERT_EQ_INT(80,w);
   UT_ASSERT(!CAPS(NULL,0));
   eODLifecycleState=kODLifecycleActive;
   od_control.od_silent_mode=TRUE;
   UT_ASSERT(!CAPS(NULL,0));
   od_control.od_silent_mode=FALSE;
   sized=FALSE;
   UT_ASSERT(!CAPS(NULL,0));
   sized=TRUE;
   UT_ASSERT_EQ_INT(OD_CANVAS_AVAILABLE,CAPS(NULL,0));
   od_control.baud=1;
   UT_ASSERT(!CAPS(NULL,OD_CANVAS_REMOTE));
   od_control.user_ansi=TRUE;
   od_control.baud=0;
   UT_ASSERT(!CAPS(NULL,OD_CANVAS_REMOTE));
   od_control.baud=1;
   sized=FALSE;
   UT_ASSERT(!CAPS(NULL,OD_CANVAS_REMOTE));
   sized=TRUE;
   UT_ASSERT_EQ_INT(OD_CANVAS_AVAILABLE|mode,CAPS(NULL,OD_CANVAS_REMOTE|mode));
   UT_ASSERT_EQ_INT(132,w);
   UT_ASSERT_EQ_INT(50,h);
}
static const UTTestCase ut_cases[]={{"effective projection before drawing",target}};
