#include "drop_strings.h"
#define UT_CUSTOM_MOCK_od_get_dropfile_source
#define UT_CUSTOM_MOCK_ODParseOpenHandle
static const char *rate;
static tODCaller test_record;
static tODTransport info;
BOOL ODCALL utm_od_get_dropfile_source(const tODCaller *r, tODDropSource *s)
{
   UT_ASSERT_EQ_PTR(&test_record,r);
   s->baud = rate;
   return r->format != CUSTOM;
}
BOOL utm_ODParseOpenHandle(const char *s, DWORD_PTR *n)
{
   UT_ASSERT_EQ_PTR(test_record.endpoint,s);
   *n=7;
   return TRUE;
}
static void methods(void)
{
   static const char * const names[] = {"","local","stdio","serial","winserial","socket","telnet","handle","uart","fossil"};
   static const INT codes[] = {OD_TRANSPORT_UNKNOWN,OD_TRANSPORT_LOCAL,OD_TRANSPORT_STDIO,
      OD_TRANSPORT_SERIAL,OD_TRANSPORT_WINSERIAL,OD_TRANSPORT_SOCKET,OD_TRANSPORT_TELNET,
      OD_TRANSPORT_HANDLE,OD_TRANSPORT_UART,OD_TRANSPORT_FOSSIL};
   unsigned i;
   rate = NULL;
   UT_ASSERT(!utt_od_get_dropfile_transport(NULL,&info));
   UT_ASSERT(!utt_od_get_dropfile_transport(&test_record,NULL));
   test_record.format=CUSTOM;
   UT_ASSERT(!utt_od_get_dropfile_transport(&test_record,&info));
   test_record.format=BBSDEVDRP;
   test_record.endpoint="7";
   for(i=0;i<10;++i)
   {
      test_record.connection=names[i];
      UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info));
      UT_ASSERT_EQ_INT(codes[i],info.method);
      UT_ASSERT_EQ_INT(i>=3 && i<=7,!!info.has_handle);
      if(info.has_handle) UT_ASSERT_EQ_UINT(7,info.handle);
      UT_ASSERT(!info.has_baud);
   }
   test_record.connection="serial";
   test_record.format=DOOR32SYS;
   UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info) && info.has_handle);
   test_record.format=DOORDROPINI;
   UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info) && info.has_handle);
   test_record.format=TRIBBSSYS;
   UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info) && !info.has_handle);
}
static void rates(void)
{
   static const char * const bad[]={"", "  ","9600N","-1","4294967296","42949672960","1 2","a"};
   unsigned i;
   test_record.format=DOOR32SYS;
   test_record.connection="local";
   for(i=0;i<sizeof(bad)/sizeof(*bad);++i)
   {
      rate=bad[i];
      UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info));
      UT_ASSERT(!info.has_baud);
   }
   rate="  \t38400\t ";
   UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info) && info.has_baud);
   UT_ASSERT_EQ_UINT(38400,info.baud);
   rate="0";
   UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info) && info.has_baud && !info.baud);
   rate="4294967295";
   UT_ASSERT(utt_od_get_dropfile_transport(&test_record,&info) && info.has_baud && info.baud==0xffffffffUL);
}
static const UTTestCase ut_cases[]={{"methods",methods},{"rates",rates}};
