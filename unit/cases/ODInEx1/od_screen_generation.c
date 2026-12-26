#define UT_CUSTOM_MOCK_od_physical_size
static WORD w,h;
BOOL ODCALL utm_od_physical_size(WORD *x, WORD *y)
{
   *x=w; *y=h; return w!=0;
}
static void changes(void)
{
   DWORD local,remote;
   local=utt_od_screen_generation(FALSE);
   remote=utt_od_screen_generation(TRUE);
   UT_ASSERT(utt_od_screen_generation(FALSE)==local);
   UT_ASSERT(utt_od_screen_generation(TRUE)==remote);
   ++dwODRemoteGeneration;
   UT_ASSERT(utt_od_screen_generation(TRUE)!=remote);
   UT_ASSERT(utt_od_screen_generation(FALSE)==local);
   ++dwODLocalGeneration;
   UT_ASSERT(utt_od_screen_generation(FALSE)!=local);
   local=utt_od_screen_generation(FALSE);
   w=80; h=24;
   UT_ASSERT(utt_od_screen_generation(FALSE)!=local);
   local=utt_od_screen_generation(FALSE);
   ++h;
   UT_ASSERT(utt_od_screen_generation(FALSE)!=local);
   remote=utt_od_screen_generation(TRUE);
   od_control.user_screenwidth=100;
   UT_ASSERT(utt_od_screen_generation(TRUE)!=remote);
   remote=utt_od_screen_generation(TRUE);
   od_control.user_screen_length=24;
   UT_ASSERT(utt_od_screen_generation(TRUE)!=remote);
}
static const UTTestCase ut_cases[]={{"destination and resize",changes}};
