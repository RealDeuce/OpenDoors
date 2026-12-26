#define UT_CUSTOM_MOCK_strcpy
char *utm_strcpy(char *d,const char *s)
{
   char *p=d;
   while((*p++=*s++) != 0) {}
   return d;
}
#define UT_CUSTOM_MOCK_ODStringCopy
#define UT_CUSTOM_MOCK_ODStringToName
static unsigned normalized;
void utm_ODStringCopy(char *d, const char *s, INT n)
{
   UT_ASSERT_EQ_UINT(36, n);
   while((*d++ = *s++) != 0) {}
}
void utm_ODStringToName(char *s) { ++normalized; }
static void apply(void)
{
   static tODTextRecord r;
   unsigned i;
   utm_strcpy(r.line[4],"65553");
   utm_strcpy(r.line[5],"Caller");
   r.value[4] = 65553L;
   r.value[1] = 19;
   r.value[2] = 19200;
   r.value[8] = 14;
   r.value[10] = 9;
   od_control.port = 1;
   for(i = 0; i <= 3; ++i)
   {
      r.value[0] = i == 3 ? 2 : i;
      r.value[9] = i;
      od_control.od_force_local = FALSE;
      od_control.od_use_socket = FALSE;
      bTelnetSocket = FALSE;
      od_control.od_open_handle = 8;
      odOverrides.fields = i == 3 ? OD_OVERRIDE_CONNECTION : 0;
      if(i == 3) od_control.port = -1;
      utt_ODApplyDoor32(&r);
      UT_ASSERT_EQ_INT(DOOR32SYS, od_control.od_info_type);
      UT_ASSERT_EQ_UINT(17, od_control.user_num);
      UT_ASSERT(!strcmp(odSourceNumber,"65553"));
      UT_ASSERT_EQ_UINT(9, od_control.od_node);
      UT_ASSERT_EQ_UINT(14, od_control.user_timelimit);
      UT_ASSERT_EQ_INT(i != 0, !!od_control.user_ansi);
      UT_ASSERT_EQ_INT(i == 2, !!od_control.user_avatar);
      UT_ASSERT_EQ_INT(i == 3, !!od_control.user_rip);
      UT_ASSERT_EQ_INT(i == 0, !!od_control.od_force_local);
      UT_ASSERT_EQ_INT(i == 2, !!bTelnetSocket);
      UT_ASSERT_EQ_UINT(i == 3 ? 8 : (i ? 19 : 0), od_control.od_open_handle);
   }
   UT_ASSERT_EQ_UINT(8, normalized);
   r.line[5][0] = 0;
   utm_strcpy(r.line[6],"Alias");
   utt_ODApplyDoor32(&r);
   UT_ASSERT(!strcmp(od_control.user_name,"Alias"));
}
static const UTTestCase ut_cases[] = {{"apply", apply}};
