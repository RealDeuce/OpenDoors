#define UT_CUSTOM_MOCK_ODDecodeUTF8
#define UT_CUSTOM_MOCK_ODSequenceRecent
#define UT_CUSTOM_MOCK_strlen
#define UT_CUSTOM_MOCK_memcmp
static BOOL recent;
static int decoded;
int utm_ODDecodeUTF8(const BYTE *s,unsigned n,DWORD *v)
{
   *v=233;
   return decoded;
}
BOOL utm_ODSequenceRecent(const tODInputDeadline *last,const tODInputDeadline *end)
{
   return recent;
}
size_t utm_strlen(const char *s) { size_t i=0; while(s[i]) ++i; return i; }
int utm_memcmp(const void *a,const void *b,size_t n) {return memcmp(a,b,n);}
static void sequences(void)
{
   DWORD key;
   BOOL extended;
   tODInputDeadline stamp={0};
#define KEY(s) utt_ODTerminalKey((const BYTE *)(s),sizeof(s)-1,&stamp,&key,&extended)
   recent=TRUE;
   UT_ASSERT_EQ_INT(0,KEY("\033"));
   UT_ASSERT_EQ_INT(0,KEY("\033[H"));
   UT_ASSERT_EQ_INT(3,KEY("\033[Axx"));
   UT_ASSERT(extended && key==OD_KEY_UP);
   UT_ASSERT_EQ_INT(0,KEY("\033O"));
   UT_ASSERT_EQ_INT(3,KEY("\033OF"));
   UT_ASSERT(extended && key==OD_KEY_END);
   UT_ASSERT_EQ_INT(4,KEY("\033[3~"));
   UT_ASSERT(extended && key==OD_KEY_DELETE);
   UT_ASSERT_EQ_INT(7,KEY("\033[H\033[2J"));
   UT_ASSERT(key==OD_KEY_PGDN);
   UT_ASSERT_EQ_INT(1,KEY("\033x"));
   UT_ASSERT(!extended && key==27);
   UT_ASSERT_EQ_INT(1,KEY("x"));
   UT_ASSERT(key=='x' && !extended);
   UT_ASSERT_EQ_INT(1,KEY("\177"));
   UT_ASSERT(key==OD_KEY_DELETE && extended);
   UT_ASSERT_EQ_INT(0,KEY("\303"));
   recent=FALSE;
   UT_ASSERT_EQ_INT(1,KEY("\303"));
   UT_ASSERT(key==0xfffd && !extended);
   decoded=-2;
   UT_ASSERT_EQ_INT(2,KEY("\344\200a"));
   UT_ASSERT_EQ_UINT(0xfffd,key);
   decoded=2;
   UT_ASSERT_EQ_INT(2,KEY("\303\251"));
   UT_ASSERT_EQ_UINT(233,key);
   UT_ASSERT_EQ_INT(1,KEY("\033"));
   UT_ASSERT_EQ_INT(3,KEY("\033[H"));
   UT_ASSERT(key==OD_KEY_HOME && extended);
}
static const UTTestCase ut_cases[]={{"terminal sequences",sequences}};
