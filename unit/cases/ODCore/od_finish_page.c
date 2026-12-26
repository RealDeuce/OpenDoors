#define UT_CUSTOM_MOCK_od_disp
static int count;
void ODCALL utm_od_disp(const char *s, INT n, BOOL local)
{
   UT_ASSERT(local && n == 1 && *s == '\r');
   if(++count==2) eODLifecycleState=kODLifecycleExitPending;
}
static void exercise(void)
{
   tODPager p={1,1,1};
   eODLifecycleState=kODLifecycleActive;
   UT_ASSERT(!utt_od_finish_page(NULL));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   UT_ASSERT(utt_od_finish_page(&p));
   UT_ASSERT(p.lines==1 && !p.after_cr);
   UT_ASSERT(utt_od_finish_page(&p));
   UT_ASSERT_EQ_INT(1,count);
   p.after_cr=1;
   UT_ASSERT(!utt_od_finish_page(&p));
   UT_ASSERT(!utt_od_finish_page(&p));
   UT_ASSERT_EQ_INT(2,count);
}
static const UTTestCase ut_cases[]={{"flush once at end of input",exercise}};
