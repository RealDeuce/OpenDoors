#define UT_CUSTOM_MOCK_od_set_dropfile_path
#define UT_CUSTOM_MOCK_od_set_overrides
#define UT_CUSTOM_MOCK_od_init
static tODCaller caller;
static unsigned fail, entered;
#define UT_CUSTOM_MOCK_od_get_dropfile_transport
static INT method;
BOOL ODCALL utm_od_get_dropfile_transport(const tODCaller *c,tODTransport *t)
{
   UT_ASSERT_EQ_PTR(c,&caller);
   t->method = method;
   return method != 0;
}
BOOL ODCALL utm_od_set_dropfile_path(const char *s)
{
   UT_ASSERT_EQ_PTR(s, caller.path);
   return fail != 1;
}
BOOL ODCALL utm_od_set_overrides(WORD fields)
{
   UT_ASSERT_EQ_UINT(OD_OVERRIDE_DROP, fields);
   return fail != 2;
}
void ODCALL utm_od_init(void)
{
   UT_ASSERT_EQ_PTR(&caller, pendingLaunch);
   ++entered;
}
static void init(void)
{
   caller.path = "x";
   utt_od_init_from(NULL);
   for(fail = 1; fail <= 3; ++fail) utt_od_init_from(&caller);
   od_control.od_disable = DIS_REMOTE_STDIO;
   method = OD_TRANSPORT_SOCKET;
   utt_od_init_from(&caller);
   method = 0;
   utt_od_init_from(&caller);
   method = OD_TRANSPORT_TELNET;
   utt_od_init_from(&caller);
   UT_ASSERT_EQ_INT(ERR_PARAMETER, od_control.od_error);
   UT_ASSERT_EQ_UINT(1, entered);
   method = OD_TRANSPORT_SERIAL;
   utt_od_init_from(&caller);
   odOverrides.fields = OD_OVERRIDE_CONNECTION;
   utt_od_init_from(&caller);
   UT_ASSERT_EQ_UINT(3, entered);
   UT_ASSERT_NULL(pendingLaunch);
}
static const UTTestCase ut_cases[] = {{"borrow through init", init}};
