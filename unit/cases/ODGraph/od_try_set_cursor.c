#define UT_CUSTOM_MOCK_od_set_cursor
static INT result;
static INT expected_row;

void ODCALL utm_od_set_cursor(INT row, INT column)
{
   UT_ASSERT_EQ_INT(expected_row, row);
   UT_ASSERT_EQ_INT(row == 1 ? 0 : 12, column);
   UT_ASSERT_EQ_INT(ERR_NONE, od_control.od_error);
   od_control.od_error = result;
}

static void placement(void)
{
   expected_row = 30;
   od_control.od_error = ERR_NOGRAPHICS;
   result = ERR_NONE;
   UT_ASSERT(utt_od_try_set_cursor(30, 12));
   result = ERR_PARAMETER;
   UT_ASSERT(!utt_od_try_set_cursor(30, 12));
   UT_ASSERT_EQ_INT(ERR_NONE, od_control.od_error);
   result = ERR_NOGRAPHICS;
   UT_ASSERT(!utt_od_try_set_cursor(30, 12));
   UT_ASSERT_EQ_INT(ERR_NOGRAPHICS, od_control.od_error);
   result = ERR_PARAMETER;
   expected_row = 1;
   UT_ASSERT(!utt_od_try_set_cursor(1, 0));
   UT_ASSERT_EQ_INT(ERR_PARAMETER, od_control.od_error);
   expected_row = 0;
   UT_ASSERT(!utt_od_try_set_cursor(0, 12));
   UT_ASSERT_EQ_INT(ERR_PARAMETER, od_control.od_error);
}
static const UTTestCase ut_cases[] = {{"cursor fit and errors", placement}};
