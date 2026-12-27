#define UT_CUSTOM_MOCK_memcpy
void *utm_memcpy(void *dst, const void *src, size_t n)
{
   size_t i;
   UT_ASSERT(n >= 1 && n <= 4);
   for(i = 0; i < n; ++i) ((char *)dst)[i] = ((const char *)src)[i];
   return dst;
}
#define UT_CUSTOM_MOCK_ODReadInput
#define UT_CUSTOM_MOCK_ODPromptChoice
#define UT_CUSTOM_MOCK_ODPromptEncode
#define UT_CUSTOM_MOCK_od_disp
#define UT_CUSTOM_MOCK_ODSyncAPIEntry
#define UT_CUSTOM_MOCK_ODSyncAPIExit

static const char *keys;
static char test_echo[64], test_line[16];
static int depth;
static BOOL ended;
#define UT_CUSTOM_MOCK_ODPromptExcess
WORD utm_ODPromptExcess(WORD count, BOOL erase)
{
   UT_ASSERT(!erase || count > 0);
   return erase ? count - 1 : count + 1;
}
static tODReadOptions o;

void utm_ODSyncAPIEntry(void) { ++depth; }
void utm_ODSyncAPIExit(void) { --depth; }

void ODCALL utm_od_disp(const char *data, INT n, BOOL local)
{
   UT_ASSERT(local);
   UT_ASSERT_EQ_INT(1, depth);
   strncat(test_echo, data, n);
   if(ended) eODLifecycleState = kODLifecycleExitPending;
}

BOOL utm_ODReadInput(tODInputEvent *ev, tODMilliSec timeout,
   WORD flags, const tODInputDeadline *end, BOOL literal)
{
   BYTE ch;
   UT_ASSERT_EQ_UINT(OD_NO_TIMEOUT, timeout);
   UT_ASSERT_EQ_INT(GETIN_UNICODE | GETIN_RAWCTRL, flags);
   UT_ASSERT(!literal);
   UT_ASSERT_EQ_INT(1, depth);
   UT_ASSERT_EQ_INT(!!(o.flags & OD_READ_DEADLINE), !!end);
   if(end)
   {
      UT_ASSERT_EQ_INT(3, end->dwSeconds);
      UT_ASSERT_EQ_INT(4, end->wMilliseconds);
   }
   if(!*keys) return FALSE;
   ch = (BYTE)*keys++;
   ev->EventType = ch == 1 ? EVENT_EXTENDED_KEY : EVENT_CHARACTER;
   ev->bFromRemote = *keys != 'l';
   ev->dwCodePoint = ch == 2 ? 0x100 : ch == 4 ? 0 : ch;
   ev->chKeyPress = ch == 2 ? 0 : (char)ch;
   return TRUE;
}

BYTE utm_ODPromptChoice(const char *choices, INT32 c)
{
   if(c == 'p') c = 'P';
   return c && strchr(choices, (int)c) ? (BYTE)c : 0;
}
unsigned utm_ODPromptEncode(char *out, DWORD ch)
{
   if(ch == 0x100) { out[0] = '\304'; out[1] = '\200'; return 2; }
   *out = (char)ch;
   return 1;
}

static void setup(const char *input)
{
   UT_ASSERT_EQ_INT(0, depth);
   memset(&o, 0, sizeof(o));
   keys = input;
   test_echo[0] = 0;
   ended = FALSE;
   eODLifecycleState = kODLifecycleActive;
   abPromptCR[0] = abPromptCR[1] = FALSE;
   od_control.baud = 9600;
   od_control.od_force_local = FALSE;
}
#define PROMPT(n,c) utt_od_read_prompt(test_line,n,c,&o)
static void editing(void)
{
   setup("\b\001\005ab\bC\r");
   o.flags = OD_READ_ECHO | OD_READ_NEWLINE;
   o.mask = '*';
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(4,NULL));
   UT_ASSERT(!strcmp(test_line,"aC"));
   UT_ASSERT(!strcmp(test_echo,"**\b \b*\r\n"));
   UT_ASSERT(abPromptCR[1]);

   setup("\rl");
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,NULL));
   UT_ASSERT(abPromptCR[0] && !abPromptCR[1]);
   setup("\r");
   od_control.baud = 0;
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,NULL));
   UT_ASSERT(abPromptCR[0] && !abPromptCR[1]);
   setup("\r");
   od_control.od_force_local = TRUE;
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,NULL));
   UT_ASSERT(abPromptCR[0] && !abPromptCR[1]);

   setup("\r");
   o.cancel = '\r';
   UT_ASSERT_EQ_INT(OD_READ_CANCELLED,PROMPT(2,NULL));
   UT_ASSERT(abPromptCR[1] && !abPromptCR[0]);
   setup("\002");
   o.cancel = 0x100;
   UT_ASSERT_EQ_INT(OD_READ_CANCELLED,PROMPT(2,NULL));
   setup("");
   o.cancel = 0xd800;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));
   o.cancel = 0xe000;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));
   o.cancel = 0x110000UL;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));

   setup("a\002bc\bX\n");
   o.flags = OD_READ_DISCARD | OD_READ_ECHO;
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(3,NULL));
   UT_ASSERT(!strcmp(test_line,"aX") && !strcmp(test_echo,"ab\b \bX"));
   setup("\001\b\005\177\003");
   o.flags = OD_READ_CONTROLS;
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,""));
   UT_ASSERT_EQ_INT(8,test_line[0]);
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,""));
   UT_ASSERT_EQ_INT(5,test_line[0]);
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,""));
   UT_ASSERT_EQ_INT(127,test_line[0]);
   o.cancel=3;
   UT_ASSERT_EQ_INT(OD_READ_CANCELLED,PROMPT(2,""));
   setup("\004A");
   o.flags = OD_READ_CONTROLS | OD_READ_UTF8;
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,""));
   UT_ASSERT_EQ_INT('A',test_line[0]);
   setup("\005p");
   o.flags = OD_READ_CONTROLS;
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(2,"PQ"));
   UT_ASSERT_EQ_INT('P',test_line[0]);
   setup("x\b\201\n");
   UT_ASSERT_EQ_INT(OD_READ_OK,PROMPT(3,NULL));
   UT_ASSERT(!*test_line && !*test_echo);
   setup("ab\177\n");
   o.flags = OD_READ_NO_EDIT;
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(4,NULL));
   UT_ASSERT(!strcmp(test_line,"ab"));
   UT_ASSERT(!*test_echo);

   setup("abc\b\n");
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(3,NULL));
   UT_ASSERT(!strcmp(test_line,"ab"));
   setup("abcd\np");
   UT_ASSERT_EQ_INT(OD_READ_INVALID, PROMPT(3,NULL));
   UT_ASSERT(!test_line[0] && *keys == 'p');

   setup("a\002\b\002\n");
   o.flags = OD_READ_UTF8 | OD_READ_ECHO;
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(4,NULL));
   UT_ASSERT(!strcmp(test_line,"a\304\200"));
   UT_ASSERT(!strcmp(test_echo,"a?\b \b?"));
   setup("\002\n");
   UT_ASSERT_EQ_INT(OD_READ_INVALID, PROMPT(4,NULL));
}

static void choices(void)
{
   setup("\002\001A");
   o.flags = OD_READ_UTF8 | OD_READ_CP437_ONLY | OD_READ_ECHO;
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(5,""));
   UT_ASSERT(!strcmp(test_line,"A") && !strcmp(test_echo,"A"));
   setup("\002\b");
   o.flags = OD_READ_CP437_ONLY | OD_READ_CONTROLS;
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(2,""));
   UT_ASSERT_EQ_INT(8, test_line[0]);
   setup("\002\002");
   o.flags = OD_READ_UTF8 | OD_READ_CP437_ONLY | OD_READ_DEADLINE | OD_READ_ECHO;
   o.seconds = 3;
   o.milliseconds = 4;
   UT_ASSERT_EQ_INT(OD_READ_TIMEOUT, PROMPT(5,""));
   UT_ASSERT(!*test_echo && !*test_line);
   setup("\002\n");
   o.flags = OD_READ_UTF8 | OD_READ_CP437_ONLY;
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(5,NULL));
   UT_ASSERT(!strcmp(test_line,"\304\200"));
   setup("\002");
   o.flags = OD_READ_UTF8 | OD_READ_NEWLINE;
   UT_ASSERT_EQ_INT(OD_READ_INVALID, PROMPT(2,""));
   UT_ASSERT(!strcmp(test_echo,"\r\n"));
   setup("\b\001\nxp");
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(2,"PQ"));
   UT_ASSERT(!strcmp(test_line, "P"));
   setup("\r");
   o.flags = OD_READ_DEFAULT | OD_READ_ECHO;
   o.default_value = 'P';
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(2,"PQ"));
   UT_ASSERT(!strcmp(test_echo,"P"));
   setup("\001\r");
   o.flags = OD_READ_ECHO;
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(2,""));
   UT_ASSERT_EQ_INT('\r',test_line[0]);
   setup("X");
   UT_ASSERT_EQ_INT(OD_READ_OK, PROMPT(2,""));
   UT_ASSERT_EQ_INT('X',test_line[0]);
}
static void interruption(void)
{
   setup("abc");
   o.flags = OD_READ_DEADLINE | OD_READ_NEWLINE | OD_READ_LOCAL_CR | OD_READ_REMOTE_CR;
   o.seconds = 3;
   o.milliseconds = 4;
   UT_ASSERT_EQ_INT(OD_READ_TIMEOUT, PROMPT(5,NULL));
   UT_ASSERT(abPromptCR[0] && abPromptCR[1]);
   UT_ASSERT(!*test_line && !*test_echo);
   setup("ab\003");
   o.cancel = 3;
   UT_ASSERT_EQ_INT(OD_READ_CANCELLED, PROMPT(5,NULL));
   UT_ASSERT(!*test_line);
   setup("");
   UT_ASSERT_EQ_INT(OD_READ_ERROR, PROMPT(5,NULL));
   setup("a");
   o.flags = OD_READ_ECHO;
   ended = TRUE;
   UT_ASSERT_EQ_INT(OD_READ_ERROR, PROMPT(5,NULL));
   setup("\n");
   o.flags = OD_READ_NEWLINE;
   ended = TRUE;
   UT_ASSERT_EQ_INT(OD_READ_ERROR, PROMPT(5,NULL));
}
static void bad_parameters(void)
{
   setup("");
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_read_prompt(NULL,2,NULL,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_read_prompt(test_line,2,NULL,NULL));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(1,NULL));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,"X\n"));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,"\177"));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,"\202"));
   o.mask = '\n';
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));
   o.mask = 127;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));
   o.mask = 0;
   o.flags = OD_READ_DEFAULT;
   o.default_value = 'Y';
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,"PQ"));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));
   o.flags = OD_READ_DEADLINE;
   o.milliseconds = 1000;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   o.flags = 0;
   eODLifecycleState = kODLifecycleTerminal;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,PROMPT(2,NULL));
   UT_ASSERT_EQ_INT(0,depth);
}
static const UTTestCase ut_cases[] = {
   {"editing and overflow",editing},
   {"single key and choices",choices},
   {"deadline and interruption",interruption},
   {"validation",bad_parameters}
};
