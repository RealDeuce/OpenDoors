#define UT_CUSTOM_MOCK_od_canvas_present_at
static tODCanvas frame;
BOOL ODCALL utm_od_canvas_present_at(tODCanvas *c,tODTerminal *t,WORD flags,WORD left,WORD top)
{
   UT_ASSERT(c==&frame && !t && !left && !top);
   return flags==OD_CANVAS_REMOTE;
}
static void present(void)
{
   UT_ASSERT(utt_od_canvas_present(&frame,NULL,OD_CANVAS_REMOTE));
   UT_ASSERT(!utt_od_canvas_present(&frame,NULL,0));
}
static const UTTestCase ut_cases[]={{"default origin",present}};
