#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
static void identity(void)
{
   BOOL local, keyed;
   const char *id,*number;
   UT_ASSERT_EQ_INT(-1,utt_od_get_launch_info_ex(NULL,NULL,NULL,NULL));
   allowed=TRUE;
   UT_ASSERT_EQ_INT(-1,utt_od_get_launch_info_ex(NULL,NULL,NULL,NULL));
   eODLifecycleState=kODLifecycleActive;
   od_control.od_info_type=DOOR32SYS;
   strcpy(odSourceNumber,"65578");
   od_control.user_num=42;
   od_control.baud=1;
   UT_ASSERT_EQ_INT(DOOR32SYS,utt_od_get_launch_info_ex(&local,&id,&number,&keyed));
   UT_ASSERT(!keyed && !local && !strcmp(id,"65578") && !strcmp(number,id));
   od_control.od_force_local=TRUE;
   pszLauncherUserID="";
   utt_od_get_launch_info_ex(NULL,&id,NULL,NULL);
   UT_ASSERT(!strcmp(id,"65578"));
   pszLauncherUserID="key";
   od_control.od_info_type=DOORDROPINI;
   UT_ASSERT_EQ_INT(DOORDROPINI,utt_od_get_launch_info_ex(&local,&id,&number,&keyed));
   UT_ASSERT(keyed && local && !strcmp(id,"key") && !strcmp(number,"65578"));
   pszLauncherUserID="65578";
   keyed=FALSE;
   utt_od_get_launch_info_ex(NULL,NULL,NULL,&keyed);
   UT_ASSERT(keyed);
   od_control.od_force_local=FALSE;
   od_control.baud=0;
   utt_od_get_launch_info_ex(&local,NULL,NULL,NULL);
   UT_ASSERT(local);
   utt_od_get_launch_info_ex(NULL,NULL,NULL,NULL);
}
static const UTTestCase ut_cases[]={{"original account and launch",identity}};
