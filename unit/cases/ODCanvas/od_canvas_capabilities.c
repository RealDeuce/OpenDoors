#define UT_CUSTOM_MOCK_ODCanvasTarget
static tODCanvas frame;
static WORD utm_ODCanvasTarget(tODCanvas *c,tODTerminal *t,WORD flags,WORD *w,WORD *h)
{
   UT_ASSERT(c==&frame && !t && w && h);
   *w=80;*h=25;
   return flags;
}
static void caps(void)
{
   UT_ASSERT_EQ_INT(7,utt_od_canvas_capabilities(&frame,NULL,7));
   UT_ASSERT_EQ_INT(0,utt_od_canvas_capabilities(&frame,NULL,0));
}
static const UTTestCase ut_cases[]={{"return target flags",caps}};
