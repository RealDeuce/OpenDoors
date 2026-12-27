#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODLoadWildcat
#define UT_CUSTOM_MOCK_ODLaunchType
#define UT_CUSTOM_MOCK_od_inspect_dropfile
#define UT_CUSTOM_MOCK_od_free_dropfile
#define UT_CUSTOM_MOCK_getenv
#define UT_CUSTOM_MOCK_free
static tODCaller test_record;
static int loaded,released,env;
static INT code;
char *utm_getenv(const char *s) {return env?"other":NULL;}
static INT utm_ODLaunchType(const char *p) {return *p=='D'?DOORSYS_GAP:DOOR32SYS;}
const char * ODCALL utm_od_inspect_dropfile(const char *p, INT mode, const INT *formats, WORD count,
   const tODCaller **r, INT *issue, char *failed, size_t capacity, INT *reason)
{UT_ASSERT(mode==OD_DROP_DETECT && count==1 && *formats==NO_DOOR_FILE); if(p[1]=='X') return "file"; *r=&test_record; return NULL;}
void ODCALL utm_od_free_dropfile(const tODCaller *r) { UT_ASSERT_EQ_PTR(&test_record,r); ++released; }
void utm_free(void *p) { (void)p; }
static INT utm_ODLoadWildcat(const char *p,const char *name,tODWildcat *wc,
   tODHostImage *image,tODControl *control,INT *why)
{
   UT_ASSERT_NULL(control);
   ++loaded;
   wc->path=code==OD_DROP_INVALID?NULL:"SYSINFO.DAT";
   *why=13;
   return code;
}
static void check(void)
{
   char path[32];
   INT reason;
   UT_ASSERT(!utt_od_check_wildcat(NULL,NULL,FALSE,path,0,&reason));
   UT_ASSERT(!utt_od_check_wildcat(NULL,NULL,FALSE,NULL,1,NULL));
   UT_ASSERT(!utt_od_check_wildcat(NULL,"file",TRUE,NULL,0,NULL));
   UT_ASSERT(!utt_od_check_wildcat(NULL,"DX",TRUE,NULL,0,NULL));
   UT_ASSERT(!utt_od_check_wildcat(NULL,"DOOR.SYS",TRUE,NULL,0,NULL));
   UT_ASSERT(released==1 && !loaded);
   test_record.format=DOORSYS_WILDCAT;
   test_record.path="DOOR.SYS";
   test_record.name="Caller";
   env=1;
   UT_ASSERT(!utt_od_check_wildcat(NULL,"DOOR.SYS",FALSE,NULL,0,NULL));
   UT_ASSERT(!loaded);
   env=0;
   UT_ASSERT(!utt_od_check_wildcat(NULL,"DOOR.SYS",FALSE,NULL,0,NULL));
   UT_ASSERT(loaded==1 && released==2);
   code=OD_DROP_IO;
   UT_ASSERT_EQ_INT(code,utt_od_check_wildcat(&test_record,NULL,FALSE,path,sizeof(path),&reason));
   UT_ASSERT(!utm_strcmp(path,"SYSINFO.DAT") && reason==13 && released==2);
   UT_ASSERT_EQ_INT(code,utt_od_check_wildcat(&test_record,NULL,FALSE,path,1,NULL));
   UT_ASSERT(!*path);
   UT_ASSERT_EQ_INT(code,utt_od_check_wildcat(&test_record,NULL,FALSE,NULL,0,NULL));
   code=OD_DROP_INVALID;
   UT_ASSERT_EQ_INT(code,utt_od_check_wildcat(&test_record,NULL,FALSE,path,sizeof(path),NULL));
   UT_ASSERT(!*path);
}
static const UTTestCase ut_cases[]={{"preflight",check}};
