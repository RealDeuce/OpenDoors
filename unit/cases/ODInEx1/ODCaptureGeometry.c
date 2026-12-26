static void source(void)
{
   static const BYTE formats[] = {DOORSYS_GAP, DOORSYS_WILDCAT, CALLINFO};
   unsigned i;
   od_control.user_screenwidth = 80;
   od_control.user_screen_length = 23;
   od_control.od_info_type = DOOR32SYS;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(80, initialGeometry.columns);
   UT_ASSERT_EQ_INT(25, initialGeometry.rows);
   UT_ASSERT_EQ_INT(23, initialGeometry.page_length);
   UT_ASSERT_EQ_INT(OD_SIZE_DEFAULT, initialGeometry.page_source);
   UT_ASSERT_EQ_INT(OD_SIZE_DEFAULT, initialGeometry.column_source);
   utt_ODCaptureGeometry(80,23);
   UT_ASSERT_EQ_INT(23, initialGeometry.rows);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.column_source);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.row_source);
   odOverrides.fields = OD_OVERRIDE_ROWS | OD_OVERRIDE_COLUMNS;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.row_source);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.column_source);
   odOverrides.fields = 0;
   for(i = 0; i < DIM(formats); ++i)
   {
      od_control.od_info_type = formats[i];
      utt_ODCaptureGeometry(0,0);
      UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.page_source);
      UT_ASSERT_EQ_INT(OD_SIZE_DEFAULT, initialGeometry.column_source);
   }
   od_control.od_info_type = RA1EXITINFO;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.column_source);
   od_control.od_info_type = RA2EXITINFO;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.column_source);
   od_control.od_info_type = CHAINTXT;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.column_source);
   od_control.od_info_type = BBSDEVDRP;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.row_source);
   od_control.od_info_type = DOORDROPINI;
   od_control.user_screen_length = 24;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_DEFAULT, initialGeometry.row_source);
   UT_ASSERT_EQ_INT(24, initialGeometry.rows);
   bDoorDropRows = bDoorDropColumns = TRUE;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_SUPPLIED, initialGeometry.row_source);
   od_control.user_screen_length = od_control.user_screenwidth = 0;
   utt_ODCaptureGeometry(0,0);
   UT_ASSERT_EQ_INT(OD_SIZE_DEFAULT, initialGeometry.row_source);
   UT_ASSERT_EQ_INT(OD_SIZE_DEFAULT, initialGeometry.column_source);
}
static const UTTestCase ut_cases[] = {{"dimension sources", source}};
