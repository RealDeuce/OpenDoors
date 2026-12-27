#define UT_CUSTOM_MOCK_od_disp
static char test_out[64];
static BOOL test_end;
static unsigned pairs;
void ODCALL utm_od_disp(const char *data, INT length, BOOL local)
{
   UT_ASSERT(local && length > 0);
   if(length == 2 && !memcmp(data,"\r\n",2)) ++pairs;
   strncat(test_out,data,length);
   if(test_end) eODLifecycleState = kODLifecycleExitPending;
}
static void chunks(void)
{
   tODPager p = {2,1,0};
   eODLifecycleState = kODLifecycleActive;
   UT_ASSERT_EQ_INT(2,utt_od_page_chunk(&p,"a\r",2));
   UT_ASSERT(p.after_cr && p.lines==1);
   UT_ASSERT_EQ_INT(0,utt_od_page_chunk(&p,NULL,0));
   UT_ASSERT(!strcmp(test_out,"a"));
   UT_ASSERT(p.after_cr);
   UT_ASSERT_EQ_INT(1,utt_od_page_chunk(&p,"\nb\n",3));
   UT_ASSERT(!p.after_cr && p.lines==2);
   UT_ASSERT_EQ_UINT(1,pairs);
   UT_ASSERT_EQ_INT(0,utt_od_page_chunk(&p,"b\n",2));
   p.lines=0;
   UT_ASSERT_EQ_INT(3,utt_od_page_chunk(&p,"b\n\f!",4));
   UT_ASSERT_EQ_INT(2,p.lines);
   p.rows=0;
   UT_ASSERT_EQ_INT(6,utt_od_page_chunk(&p,"\f!\r\n\nc",6));
   UT_ASSERT(!strcmp(test_out,"a\r\nb\r\n!\r\n\r\nc"));
   p.rows=2; p.lines=0;
   UT_ASSERT_EQ_INT(3,utt_od_page_chunk(&p,"abc",3));
   UT_ASSERT_EQ_INT(2,utt_od_page_chunk(&p,"x\fy",3));
   UT_ASSERT(!strcmp(test_out,"a\r\nb\r\n!\r\n\r\ncabcx"));
   UT_ASSERT_EQ_INT(0,utt_od_page_chunk(&p,NULL,0));
   UT_ASSERT_EQ_INT(-1,utt_od_page_chunk(NULL,"x",1));
   UT_ASSERT_EQ_INT(-1,utt_od_page_chunk(&p,NULL,1));
   UT_ASSERT_EQ_INT(-1,utt_od_page_chunk(&p,"x",-1));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   p.lines=0;
   test_out[0]=0;
   UT_ASSERT_EQ_INT(6,utt_od_page_chunk(&p,"\rX\r\r\n\r",6));
   UT_ASSERT(!strcmp(test_out,"\rX\r\r\n") && p.after_cr);
   UT_ASSERT_EQ_INT(1,utt_od_page_chunk(&p,"\f",1));
   UT_ASSERT(!strcmp(test_out,"\rX\r\r\n\r") && !p.after_cr);
   p.lines=0; test_end=TRUE;
   p.after_cr=1;
   UT_ASSERT_EQ_INT(-1,utt_od_page_chunk(&p,"Z",1));
   eODLifecycleState = kODLifecycleActive;
   p.after_cr=0;
   UT_ASSERT_EQ_INT(-1,utt_od_page_chunk(&p,"xx\n",3));
   UT_ASSERT_EQ_INT(-1,utt_od_page_chunk(&p,"x",1));
   eODLifecycleState = kODLifecycleActive;
   UT_ASSERT_EQ_INT(-1,utt_od_page_chunk(&p,"\n",1));
}
static const UTTestCase ut_cases[] = {{"header, CRLF, form feed, nonstop and disconnect",chunks}};
