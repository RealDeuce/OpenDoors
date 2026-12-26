#define UT_CUSTOM_MOCK_strlen
size_t utm_strlen(const char *s) {size_t n=0; while(s[n]) ++n; return n;}
#define UT_CUSTOM_MOCK_od_write_literal
#define UT_CUSTOM_MOCK_ODReadInput
#define UT_CUSTOM_MOCK_od_disp_str
#define UT_CUSTOM_MOCK_ODSyncAPIEntry
#define UT_CUSTOM_MOCK_ODSyncAPIExit
static int depth;
static const char *keys;
static char output[64];
void utm_ODSyncAPIEntry(void) { ++depth; }
void utm_ODSyncAPIExit(void) { --depth; }
void ODCALL utm_od_disp_str(const char *msg)
{
   UT_ASSERT_EQ_INT(1,depth);
   strcat(output,msg);
   if(*msg == '!') eODLifecycleState = kODLifecycleExitPending;
}
void ODCALL utm_od_write_literal(const char *s, INT n, INT attribute)
{
   UT_ASSERT_EQ_INT(14,attribute);
   UT_ASSERT_EQ_INT(3,n);
   UT_ASSERT_EQ_INT(1,depth);
   strncat(output,s,n);
}
BOOL utm_ODReadInput(tODInputEvent *ev, tODMilliSec timeout,
   WORD flags, const tODInputDeadline *end, BOOL literal)
{
   UT_ASSERT_EQ_UINT(OD_NO_TIMEOUT,timeout);
   UT_ASSERT_EQ_INT(GETIN_UNICODE | GETIN_RAWCTRL,flags);
   UT_ASSERT(!literal);
   UT_ASSERT_EQ_INT(1,depth);
   if(end) { UT_ASSERT_EQ_UINT(12,end->dwSeconds); UT_ASSERT_EQ_UINT(90,end->wMilliseconds); }
   if(!*keys) return FALSE;
   ev->EventType = *keys == 1 ? EVENT_EXTENDED_KEY : EVENT_CHARACTER;
   ev->bFromRemote = *keys != '\n';
   ev->dwCodePoint = *keys++;
   return TRUE;
}
static void pause_keys(void)
{
   tODReadOptions o;
   DWORD key = 72;
   memset(&o,0,sizeof(o));
   od_control.od_press_key = "Enter";
   od_control.baud = 9600;
   eODLifecycleState = kODLifecycleActive;
   keys = "\001\001x\r\nY";
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,NULL,FALSE,&o));
   UT_ASSERT(!key && !strcmp(output,"Press any key to continue\r\n"));
   *output = 0;
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,NULL,TRUE,&o));
   UT_ASSERT(key == 13 && abPromptCR[1] && !strcmp(output,"Enter\r\n"));
   *output = 0;
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,"Go",TRUE,&o));
   UT_ASSERT(key == 13 && !abPromptCR[0] && !strcmp(output,"Go\r\n"));
   keys = "\r\rY";
   od_control.baud = 0;
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,"",TRUE,&o));
   UT_ASSERT(abPromptCR[0]);
   od_control.od_force_local = TRUE;
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,"",TRUE,&o));
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,"",FALSE,&o));
   UT_ASSERT(key == 'Y');
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_pause(&key,"",FALSE,&o));
   *output=0; keys="YY";
   o.flags=OD_PAUSE_INLINE|OD_PAUSE_ATTRIBUTE; o.mask=14;
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,"Ok?",FALSE,&o));
   UT_ASSERT(!strcmp(output,"Ok?"));
   o.flags=OD_PAUSE_ATTRIBUTE;
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,"Ok?",FALSE,&o));
   UT_ASSERT(!strcmp(output,"Ok?Ok?\r\n"));
   o.flags = OD_READ_LOCAL_CR | OD_READ_REMOTE_CR | OD_READ_DEADLINE;
   o.seconds = 12; o.milliseconds = 90;
   UT_ASSERT_EQ_INT(OD_READ_TIMEOUT,utt_od_pause(&key,"",FALSE,&o));
   UT_ASSERT(key == 'Y' && abPromptCR[0] && abPromptCR[1]);
   od_control.od_press_key = NULL;
   keys = "\r";
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_pause(&key,NULL,TRUE,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_pause(&key,"!",FALSE,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_pause(NULL,NULL,FALSE,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_pause(&key,NULL,TRUE,NULL));
   o.milliseconds = 1000;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_pause(&key,NULL,FALSE,&o));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   UT_ASSERT_EQ_INT(0,depth);
}
static const UTTestCase ut_cases[] = {{"any key and Enter",pause_keys}};
