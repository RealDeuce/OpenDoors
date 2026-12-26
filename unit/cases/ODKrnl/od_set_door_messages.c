#define UT_CUSTOM_MOCK_ODSessionTimeGet
#define UT_CUSTOM_MOCK_ODSyncAPIEntry
#define UT_CUSTOM_MOCK_ODSyncAPIExit

#define UT_CUSTOM_MOCK_od_get_exit_info
static tODExitInfo snapshot;
static BOOL closing;
const tODExitInfo *ODCALL utm_od_get_exit_info(void)
{
   return closing ? &snapshot : NULL;
}

static int depth;
void utm_ODSyncAPIEntry(void)
{
   ++depth;
}

void utm_ODSyncAPIExit(void)
{
   --depth;
}

#define UT_CUSTOM_MOCK_strlen
#define UT_CUSTOM_MOCK_strcpy
size_t utm_strlen(const char *s) { size_t n=0; while(s[n]) ++n; return n; }
char *utm_strcpy(char *d,const char *s) { char *p=d; while((*p++=*s++)!=0) {} return d; }
static void exercise(void)
{
   static char large[257];
   char text[]="warning %s";
   eODLifecycleState = kODLifecycleNeverStarted;
   UT_ASSERT(!utt_od_set_door_messages(NULL,NULL));
   eODLifecycleState = kODLifecycleActive;
   closing=TRUE;
   UT_ASSERT(!utt_od_set_door_messages(NULL,NULL));
   closing=FALSE;
   UT_ASSERT(utt_od_set_door_messages(text,"expired"));
   text[0]=0;
   memset(large,'a',256);
   UT_ASSERT(!utt_od_set_door_messages(large,""));
   UT_ASSERT(!utt_od_set_door_messages("",large));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
   UT_ASSERT(!strcmp(szDoorWarning,"warning %s"));
   UT_ASSERT(!strcmp(szDoorExpiry,"expired"));
   large[255]=0;
   UT_ASSERT(utt_od_set_door_messages(large,""));
   UT_ASSERT(bDoorWarningText && bDoorExpiryText && !*szDoorExpiry);
   UT_ASSERT(utt_od_set_door_messages(NULL,"ok"));
   UT_ASSERT(utt_od_set_door_messages("ok",NULL));
   UT_ASSERT(utt_od_set_door_messages(NULL,NULL));
   UT_ASSERT(!bDoorWarningText && !bDoorExpiryText);
   UT_ASSERT_EQ_INT(0,depth);
}
static const UTTestCase ut_cases[] = {{"set_door_messages",exercise}};
