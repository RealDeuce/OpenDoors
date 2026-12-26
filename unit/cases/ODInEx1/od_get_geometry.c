#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
static BOOL allowed;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_ODDetectGeometry
static BOOL detect;
static BOOL utm_ODDetectGeometry(WORD *c, WORD *r)
{
   *c = 112;
   *r = 33;
   return detect;
}
#endif
static void query(void)
{
   tODGeometry g;
   initialGeometry.page_length = od_control.user_screen_length = 23;
   initialGeometry.rows = 25;
   initialGeometry.columns = 80;
   UT_ASSERT(!utt_od_get_geometry(&g));
   allowed = TRUE;
   UT_ASSERT(!utt_od_get_geometry(&g));
   bODInitialized = TRUE;
   UT_ASSERT(!utt_od_get_geometry(NULL));
   UT_ASSERT(utt_od_get_geometry(&g));
   UT_ASSERT_EQ_INT(25, g.rows);
   od_control.user_screen_length = 42;
   UT_ASSERT(utt_od_get_geometry(&g));
   UT_ASSERT_EQ_INT(42,g.page_length);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED,g.page_source);
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   od_control.baud = 1;
   detect = TRUE;
   UT_ASSERT(utt_od_get_geometry(&g));
   UT_ASSERT_EQ_INT(80,g.columns);
   od_control.baud = 0;
   UT_ASSERT(utt_od_get_geometry(&g));
   UT_ASSERT_EQ_INT(112,g.columns);
   od_control.baud = 1;
   od_control.od_force_local = TRUE;
   UT_ASSERT(utt_od_get_geometry(&g));
   UT_ASSERT_EQ_INT(112,g.columns);
   UT_ASSERT_EQ_INT(33,g.rows);
   UT_ASSERT_EQ_INT(OD_SIZE_DETECTED,g.column_source);
   UT_ASSERT_EQ_INT(OD_SIZE_DETECTED,g.row_source);
   initialGeometry.column_source = OD_SIZE_SUPPLIED;
   initialGeometry.row_source = OD_SIZE_SUPPLIED;
   UT_ASSERT(utt_od_get_geometry(&g));
   UT_ASSERT_EQ_INT(80,g.columns);
   UT_ASSERT_EQ_INT(25,g.rows);
#endif
}
static const UTTestCase ut_cases[] = {{"local and remote", query}};
