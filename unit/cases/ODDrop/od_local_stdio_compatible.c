#define UT_CUSTOM_MOCK_getenv
#define UT_CUSTOM_MOCK_ODLaunchType
#define UT_CUSTOM_MOCK_ODFileAccessMode
#define UT_CUSTOM_MOCK_ODBBSDevAbsolutePath
#define UT_CUSTOM_MOCK_od_inspect_dropfile
#define UT_CUSTOM_MOCK_od_get_dropfile_transport
#define UT_CUSTOM_MOCK_od_free_dropfile
static char *bbs, *ini;
static INT type, method, seen;
static BOOL invalid, absent, relative;
static tODCaller caller;
char *utm_getenv(const char *p) {return *p=='B'?bbs:ini;}
static INT utm_ODLaunchType(const char *p) {return type;}
BOOL utm_ODFileAccessMode(const char *p,int mode) {return absent;}
BOOL utm_ODBBSDevAbsolutePath(const char *p) {return !relative;}
const char * ODCALL utm_od_inspect_dropfile(const char *path,INT mode,const INT *formats,WORD count,const tODCaller **r,INT *category,
   char *failed, size_t capacity, INT *reason)
{
   *r=&caller; seen=*formats;
   return invalid?"invalid":NULL;
}
BOOL ODCALL utm_od_get_dropfile_transport(const tODCaller *r,tODTransport *out)
{ out->method=method; return method!=0; }
void ODCALL utm_od_free_dropfile(const tODCaller *r) {UT_ASSERT_EQ_PTR(&caller,r);}
static void check(void)
{
   UT_ASSERT(utt_od_local_stdio_compatible(NULL,TRUE));
   bbs="handoff";ini="ini";
   method=OD_TRANSPORT_SOCKET;
   UT_ASSERT(!utt_od_local_stdio_compatible("door32.sys",FALSE));
   UT_ASSERT_EQ_INT(BBSDEVDRP,seen);
   UT_ASSERT(!utt_od_local_stdio_compatible("door32.sys",TRUE));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE,seen);
   relative=TRUE;
   UT_ASSERT(!utt_od_local_stdio_compatible(NULL,FALSE));
   bbs=NULL;
   UT_ASSERT(!utt_od_local_stdio_compatible("dir",FALSE));
   relative=FALSE;
   method=OD_TRANSPORT_TELNET;
   UT_ASSERT(!utt_od_local_stdio_compatible(NULL,FALSE));
   UT_ASSERT_EQ_INT(DOORDROPINI,seen);
   type=DOOR32SYS; method=OD_TRANSPORT_STDIO;
   UT_ASSERT(utt_od_local_stdio_compatible("file",FALSE));
   UT_ASSERT_EQ_INT(NO_DOOR_FILE,seen);
   absent=TRUE;
   UT_ASSERT(utt_od_local_stdio_compatible("file",FALSE));
   UT_ASSERT_EQ_INT(DOORDROPINI,seen);
   type=DOORDROPINI; UT_ASSERT(utt_od_local_stdio_compatible("file",FALSE));
   type=BBSDEVDRP; UT_ASSERT(utt_od_local_stdio_compatible("file",FALSE));
   type=NO_DOOR_FILE;
   method=0; UT_ASSERT(!utt_od_local_stdio_compatible("file",FALSE));
   UT_ASSERT(utt_od_local_stdio_compatible("",TRUE));
   invalid=TRUE;
   UT_ASSERT(!utt_od_local_stdio_compatible(NULL,FALSE));
   ini=NULL;
   UT_ASSERT(utt_od_local_stdio_compatible(NULL,FALSE));
   UT_ASSERT(utt_od_local_stdio_compatible("file",FALSE));
}
static const UTTestCase ut_cases[]={{"winning handoff",check}};
