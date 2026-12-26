#define UT_CUSTOM_MOCK_ODLaunchType
#define UT_CUSTOM_MOCK_ODLaunchLines
#define UT_CUSTOM_MOCK_ODLaunchDoor32
#define UT_CUSTOM_MOCK_ODDescribeLegacy
#define UT_CUSTOM_MOCK_calloc
#define UT_CUSTOM_MOCK_free
static tODTextRecord text;
static INT type;
static BOOL valid, lines, oom;
static INT utm_ODLaunchType(const char *p) { return type; }
static BOOL utm_ODLaunchLines(FILE *f,tODTextRecord *t) { return lines; }
static BOOL utm_ODLaunchDoor32(tODLaunch *r,BOOL blank) { UT_ASSERT(blank); return valid; }
static BOOL utm_ODDescribeLegacy(tODLaunch *r) { UT_ASSERT_EQ_INT(type,r->info.format); return valid; }
void *utm_calloc(size_t a,size_t b) { return oom ? NULL : &text; }
void utm_free(void *p) { UT_ASSERT_EQ_PTR(&text,p); }
static void check(void)
{
   FILE *f=(FILE *)&text;
   oom=TRUE;
   UT_ASSERT(!utt_ODCheckPrimary(f,"x"));
   oom=FALSE;
   UT_ASSERT(!utt_ODCheckPrimary(f,"x"));
   lines=TRUE;
   type=DOOR32SYS;
   UT_ASSERT(!utt_ODCheckPrimary(f,"x"));
   valid=TRUE;
   UT_ASSERT(utt_ODCheckPrimary(f,"x"));
   type=DOORSYS_GAP;
   UT_ASSERT(utt_ODCheckPrimary(f,"x"));
}
static const UTTestCase ut_cases[] = {{"direct validation",check}};
