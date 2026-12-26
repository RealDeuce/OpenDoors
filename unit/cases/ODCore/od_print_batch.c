#define UT_CUSTOM_MOCK_od_supports_color
#define UT_CUSTOM_MOCK_od_set_attrib
#define UT_CUSTOM_MOCK_od_disp
#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
#define UT_CUSTOM_MOCK_ODSyncAPIEntry
#define UT_CUSTOM_MOCK_ODSyncAPIExit
static BOOL allowed,color,fail;
static INT depth,attrs,writes;
static INT history[16];
BOOL utm_ODSyncPublicCallAllowed(void) {return allowed;}
void utm_ODSyncAPIEntry(void) {++depth;}
void utm_ODSyncAPIExit(void) {--depth;}
BOOL ODCALL utm_od_supports_color(void) {return color;}
void ODCALL utm_od_set_attrib(INT n)
{
   UT_ASSERT_EQ_INT(1,depth);
   od_control.od_cur_attrib=n;
   history[attrs++]=n;
}
void ODCALL utm_od_disp(const char *data, INT n, BOOL local)
{
   UT_ASSERT_EQ_INT(1,depth);
   UT_ASSERT(n==1 && *data=='%' && local);
   ++writes;
   if(fail) eODLifecycleState=kODLifecycleExitPending;
}
static void batch(void)
{
   static tODLiteralRun runs[]={{"%",1,4},{"%",1,4},{"",0,3},{"%",1,2}};
   tODLiteralRun invalid[2]={{"%",1,4},{NULL,1,3}};
   eODLifecycleState=kODLifecycleActive;
   UT_ASSERT(!utt_od_print_batch(runs,4));
   allowed=TRUE;
   UT_ASSERT(!utt_od_print_batch(runs,-1));
   UT_ASSERT(!utt_od_print_batch(NULL,1));
   UT_ASSERT(!utt_od_print_batch(invalid,2));
   invalid[1].data="%"; invalid[1].size=-1;
   UT_ASSERT(!utt_od_print_batch(invalid,2));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   UT_ASSERT(utt_od_print_batch(NULL,0));
   UT_ASSERT_EQ_INT(0,writes);
   UT_ASSERT(utt_od_print_batch(runs,4));
   UT_ASSERT(attrs==0 && writes==3);
   color=TRUE;
   od_control.od_cur_attrib=-1;
   UT_ASSERT(utt_od_print_batch(runs+2,1));
   UT_ASSERT_EQ_INT(0,attrs);
   attrs=0;
   od_control.od_cur_attrib=14;
   UT_ASSERT(utt_od_print_batch(runs,4));
   UT_ASSERT(writes==6 && attrs==3 && history[0]==4 && history[1]==2 && history[2]==14);
   od_control.od_cur_attrib=-1;
   UT_ASSERT(utt_od_print_batch(runs,4));
   UT_ASSERT_EQ_INT(7,history[5]);
   od_control.od_cur_attrib=2;
   UT_ASSERT(utt_od_print_batch(runs,4));
   UT_ASSERT_EQ_INT(8,attrs);
   fail=TRUE;
   UT_ASSERT(!utt_od_print_batch(runs,4));
   UT_ASSERT_EQ_INT(13,writes);
   UT_ASSERT_EQ_INT(2,od_control.od_cur_attrib);
   UT_ASSERT(!utt_od_print_batch(runs,4));
   UT_ASSERT_EQ_INT(13,writes);
   UT_ASSERT_EQ_INT(0,depth);
}
static const UTTestCase ut_cases[]={{"temporary color runs, validation and exit",batch}};
