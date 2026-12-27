#define UT_CUSTOM_MOCK_od_read_prompt
#define UT_CUSTOM_MOCK_od_disp_str
static char test_out[256];
static const char *keys;
static int reads;
void ODCALL utm_od_disp_str(const char *text)
{
   strcat(test_out,text);
   if(*text == '!') eODLifecycleState = kODLifecycleExitPending;
}
INT ODCALL utm_od_read_prompt(char *buf, WORD size, const char *choices,
   const tODReadOptions *o)
{
   UT_ASSERT_EQ_INT(2,size);
   UT_ASSERT_EQ_INT(27,o->cancel);
   UT_ASSERT_EQ_INT(OD_READ_DEADLINE | (reads ? 0 : OD_READ_REMOTE_CR),o->flags);
   UT_ASSERT_EQ_INT(12,o->seconds);
   ++reads;
   if(!*keys) return OD_READ_TIMEOUT;
   UT_ASSERT(strchr(choices,*keys));
   buf[0] = *keys++;
   return OD_READ_OK;
}
static void selection(void)
{
   const char *items[3];
   tODReadOptions o;
   WORD index = 9;
   items[0]="A"; items[1]="B"; items[2]="C";
   memset(&o,0,sizeof(o));
   o.flags = OD_READ_DEADLINE | OD_READ_REMOTE_CR | OD_READ_ECHO;
   o.seconds = 12;
   eODLifecycleState = kODLifecycleActive;
   keys = "NPN1";
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_select(&index,items,3,2,&o));
   UT_ASSERT(index == 2 && reads == 4);
   UT_ASSERT(strstr(test_out,"1. C\r\n[P]rev [Q]uit\r\n"));
   UT_ASSERT(strstr(test_out,"2. B\r\n[N]ext [Q]uit\r\n"));
   keys = "Q";
   reads = 0;
   UT_ASSERT_EQ_INT(OD_READ_CANCELLED,utt_od_select(&index,items,1,2,&o));
   reads = 0;
   UT_ASSERT_EQ_INT(OD_READ_TIMEOUT,utt_od_select(&index,items,1,1,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(NULL,items,1,1,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(&index,NULL,1,1,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(&index,items,0,1,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(&index,items,1,0,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(&index,items,1,10,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(&index,items,1,1,NULL));
   items[1] = NULL;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(&index,items,2,1,&o));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   items[0] = "!";
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select(&index,items,1,1,&o));
   UT_ASSERT_EQ_INT(2,index);
}
static const UTTestCase ut_cases[] = {{"navigation and cancellation",selection}};
