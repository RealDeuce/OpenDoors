static void separate(void)
{
   tODCanvas c;
   c.last[0].valid=c.last[1].valid=TRUE;
   utt_od_canvas_invalidate(NULL,FALSE);
   utt_od_canvas_invalidate(&c,TRUE);
   UT_ASSERT(c.last[0].valid && !c.last[1].valid);
   utt_od_canvas_invalidate(&c,FALSE);
   UT_ASSERT(!c.last[0].valid);
}
static const UTTestCase ut_cases[]={{"per destination",separate}};
