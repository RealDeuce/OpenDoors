#define UT_CUSTOM_MOCK_od_supports_color
#define UT_CUSTOM_MOCK_od_set_attrib
#define UT_CUSTOM_MOCK_od_init
#define UT_CUSTOM_MOCK_od_disp
#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
#define UT_CUSTOM_MOCK_ODSyncAPIEntry
#define UT_CUSTOM_MOCK_ODSyncAPIExit
static unsigned depth;
void utm_ODSyncAPIEntry(void) { ++depth; }
void utm_ODSyncAPIExit(void) { --depth; }
static BOOL allowed, color, fail;
static int order[10], count;
BOOL utm_ODSyncPublicCallAllowed(void) { return allowed; }
BOOL ODCALL utm_od_supports_color(void) { return color; }
void ODCALL utm_od_set_attrib(INT n) { order[count++] = n; }
void ODCALL utm_od_init(void) { order[count++] = -2; bODInitialized = !fail; }
void ODCALL utm_od_disp(const char *p, INT n, BOOL local)
{
   UT_ASSERT_EQ_INT(1, depth);
   UT_ASSERT_EQ_INT('%', *p);
   UT_ASSERT_EQ_INT(1, n);
   UT_ASSERT(local);
   order[count++] = -1;
}
static void output(void)
{
   allowed = FALSE;
   bODInitialized = FALSE;
   utt_od_write_literal("%", 1, 4);
   UT_ASSERT_EQ_INT(0, count);
   allowed = TRUE;
   utt_od_write_literal(NULL, 1, 4);
   utt_od_write_literal("%", -1, 4);
   utt_od_write_literal("%", 1, -1);
   utt_od_write_literal("%", 1, 256);
   UT_ASSERT_EQ_INT(ERR_PARAMETER, od_control.od_error);
   utt_od_write_literal("%", 0, 4);
   UT_ASSERT_EQ_INT(0, count);
   color = FALSE;
   utt_od_write_literal("%", 1, 4);
   UT_ASSERT_EQ_INT(2, count);
   UT_ASSERT_EQ_INT(-2, order[0]);
   UT_ASSERT_EQ_INT(-1, order[1]);
   color = TRUE;
   od_control.od_cur_attrib = 14;
   utt_od_write_literal("%", 1, 4);
   UT_ASSERT_EQ_INT(4, order[2]);
   UT_ASSERT_EQ_INT(-1, order[3]);
   UT_ASSERT_EQ_INT(14, order[4]);
   od_control.od_cur_attrib = -1;
   utt_od_write_literal("%", 1, 0);
   UT_ASSERT_EQ_INT(0, order[5]);
   UT_ASSERT_EQ_INT(-1, order[6]);
   UT_ASSERT_EQ_INT(7, order[7]);
   UT_ASSERT_EQ_INT(0, depth);
   bODInitialized = FALSE;
   fail = TRUE;
   utt_od_write_literal("%", 1, 4);
   UT_ASSERT_EQ_INT(9, count);
   eODLifecycleState = kODLifecycleExitPending;
   utt_od_write_literal("%", 1, 4);
   UT_ASSERT_EQ_INT(10, count);
}
static const UTTestCase ut_cases[] = {{"literal display and restoration", output}};
