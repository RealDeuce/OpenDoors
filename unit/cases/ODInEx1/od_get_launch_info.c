#define UT_CUSTOM_MOCK_od_get_launch_info_ex
INT ODCALL utm_od_get_launch_info_ex(BOOL *local, const char **id,
   const char **number, BOOL *keyed)
{
   UT_ASSERT(local && id && number && !keyed);
   *local = TRUE;
   *id = "key";
   *number = "42";
   return DOORDROPINI;
}
static void forward(void)
{
   BOOL local = FALSE;
   const char *id, *number;
   UT_ASSERT_EQ_INT(DOORDROPINI,utt_od_get_launch_info(&local,&id,&number));
   UT_ASSERT(local && !strcmp(id,"key") && !strcmp(number,"42"));
}
static const UTTestCase ut_cases[] = {{"forward",forward}};
