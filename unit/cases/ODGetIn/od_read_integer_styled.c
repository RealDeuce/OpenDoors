#define READ_PLAIN(r,l,h,msg,o) utt_od_read_integer_styled(r,l,h,msg,o,-1)
#define UT_CUSTOM_MOCK_od_write_literal
#define UT_CUSTOM_MOCK_strlen
static unsigned painted;
size_t utm_strlen(const char *s) { (void)s; return 5; }
void ODCALL utm_od_write_literal(const char *s,INT n,INT attr)
{
   UT_ASSERT(n == 5 && attr == 14 && !strcmp(s,"Again"));
   ++painted;
}
#define UT_CUSTOM_MOCK_od_read_prompt
#define UT_CUSTOM_MOCK_od_disp_str

static const char *response;
static unsigned attempts, complaints;
static INT answer;
static BOOL stop;
static tODReadOptions o;
static INT32 value;

INT ODCALL utm_od_read_prompt(char *buf, WORD size, const char *choices,
   const tODReadOptions *options)
{
   UT_ASSERT(!choices && size >= 12);
   UT_ASSERT(!(options->flags & (OD_READ_DEFAULT | OD_READ_DISCARD | OD_READ_CONTROLS)));
   UT_ASSERT_EQ_UINT(o.seconds, options->seconds);
   if(attempts) UT_ASSERT(!(options->flags & (OD_READ_LOCAL_CR | OD_READ_REMOTE_CR)));
   if(attempts++ > 1) return OD_READ_ERROR;
   strcpy(buf, attempts == 1 ? response : "17");
   return attempts == 1 ? answer : OD_READ_OK;
}
void ODCALL utm_od_disp_str(const char *text)
{
   UT_ASSERT(!strcmp(text, "Again"));
   ++complaints;
   if(stop) eODLifecycleState = kODLifecycleExitPending;
}
static void setup(const char *input)
{
   memset(&o,0,sizeof(o));
   o.flags = OD_READ_DISCARD | OD_READ_CONTROLS | OD_READ_DEADLINE | OD_READ_LOCAL_CR | OD_READ_REMOTE_CR;
   o.seconds = 150;
   attempts = complaints = 0;
   response = input;
   answer = OD_READ_OK;
   stop = FALSE;
   value = 123;
   eODLifecycleState = kODLifecycleActive;
}

#define READ(min,max,retry) READ_PLAIN(&value,min,max,retry,&o)
#define LOW (-2147483647L-1)
#define HIGH 2147483647L
static void bounds(void)
{
   static const char *bad[] = {"2147483648","-2147483649","+", "-", "", "1a", " 5", "5/", "42949672960"};
   unsigned i;
   for(i=0;i<sizeof(bad)/sizeof(bad[0]);++i)
   {
      setup(bad[i]);
      UT_ASSERT_EQ_INT(OD_READ_INVALID,READ(LOW,HIGH,NULL));
      UT_ASSERT(value == 123);
   }
   setup("-2147483648");
   UT_ASSERT_EQ_INT(OD_READ_OK,READ(LOW,HIGH,NULL));
   UT_ASSERT(value == LOW);
   setup("+2147483647");
   UT_ASSERT_EQ_INT(OD_READ_OK,READ(LOW,HIGH,NULL));
   UT_ASSERT(value == HIGH);
   setup("-004");
   UT_ASSERT_EQ_INT(OD_READ_OK,READ(-5,-4,NULL));
   UT_ASSERT(value == -4);
   setup("0200");
   UT_ASSERT_EQ_INT(OD_READ_INVALID,READ(5,20,NULL));
   setup("4");
   UT_ASSERT_EQ_INT(OD_READ_INVALID,READ(5,20,NULL));
}
static void retry_and_interrupt(void)
{
   setup("0200");
   UT_ASSERT_EQ_INT(OD_READ_OK,READ(5,20,"Again"));
   UT_ASSERT_EQ_INT(1,complaints);
   UT_ASSERT(value == 17);
   setup("");
   answer = OD_READ_INVALID;
   UT_ASSERT_EQ_INT(OD_READ_OK,READ(5,20,""));
   UT_ASSERT_EQ_INT(0,complaints);
   UT_ASSERT(value == 17);
   setup("99");
   stop = TRUE;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,READ(5,20,"Again"));
   UT_ASSERT_EQ_INT(1,attempts);
   setup("");
   answer = OD_READ_CANCELLED;
   UT_ASSERT_EQ_INT(OD_READ_CANCELLED,READ(5,20,"Again"));
   answer = OD_READ_TIMEOUT;
   attempts = 0;
   UT_ASSERT_EQ_INT(OD_READ_TIMEOUT,READ(5,20,NULL));
}
static void options(void)
{
   setup("");
   UT_ASSERT_EQ_INT(OD_READ_ERROR,READ_PLAIN(NULL,5,20,NULL,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,READ_PLAIN(&value,5,20,NULL,NULL));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,READ(5,4,NULL));
   o.flags |= OD_READ_DEFAULT;
   o.default_value = 4;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,READ(5,20,NULL));
   o.default_value = 21;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,READ(5,20,NULL));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   UT_ASSERT_EQ_INT(0,attempts);
   o.default_value = 11;
   UT_ASSERT_EQ_INT(OD_READ_OK,READ(5,20,NULL));
   UT_ASSERT(value == 11);
   setup("7");
   o.flags |= OD_READ_DEFAULT;
   o.default_value = 5;
   UT_ASSERT_EQ_INT(OD_READ_OK,READ(5,20,NULL));
   UT_ASSERT(value == 7);
}
static void styled(void)
{
   setup("bad");
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_read_integer_styled(&value,5,20,"Again",&o,256));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_read_integer_styled(&value,5,20,"Again",&o,-2));
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_read_integer_styled(&value,5,20,"Again",&o,14));
   UT_ASSERT(value==17 && painted==1 && !complaints);
}
static const UTTestCase ut_cases[] = {
   {"temporary retry color",styled},
   {"whole response and signed limits",bounds},
   {"retry and interruption",retry_and_interrupt},
   {"default validation",options}
};
