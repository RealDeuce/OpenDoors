#define UT_CUSTOM_MOCK_ODScrnDisplayString
#define UT_CUSTOM_MOCK_ODScrnSetAttribute
#define UT_CUSTOM_MOCK_ODScrnSetCursorPos
#define UT_CUSTOM_MOCK_od_can_page
static BOOL ut_allowed;
static char ut_text[16];
static unsigned ut_text_calls;
static unsigned ut_cursor_calls;
static BYTE ut_attributes[4];
static unsigned ut_attribute_calls;

BOOL ODCALL utm_od_can_page(void)
{
   UT_ASSERT_EQ_INT(PAGE_USE_HOURS, od_control.od_okaytopage);
   return ut_allowed;
}

void ODCALL utm_ODScrnSetCursorPos(BYTE column, BYTE row)
{
   ++ut_cursor_calls;
   UT_ASSERT_EQ_UINT(60, column);
   UT_ASSERT_EQ_UINT(24, row);
}

void ODCALL utm_ODScrnSetAttribute(BYTE attribute)
{
   UT_ASSERT(ut_attribute_calls < sizeof(ut_attributes));
   ut_attributes[ut_attribute_calls++] = attribute;
}

void ODCALL utm_ODScrnDisplayString(const char *text)
{
   size_t length = strlen(text);
   UT_ASSERT(length < sizeof(ut_text));
   memcpy(ut_text, text, length + 1);
   ++ut_text_calls;
}

static void reset_page(INT mode, int allowed)
{
   ut_allowed = allowed;
   od_control.od_okaytopage = mode;
   ut_text[0] = '\0';
   ut_text_calls = 0;
   ut_cursor_calls = 0;
   ut_attribute_calls = 0;
}

static void expect_page(INT mode, int allowed, const char *expected)
{
   reset_page(mode, allowed);
   utt_ODRADisplayPageInfo();
   UT_ASSERT_EQ_UINT(1, ut_cursor_calls);
   UT_ASSERT_EQ_UINT(1, ut_text_calls);
   UT_ASSERT(strcmp(expected, ut_text) == 0);
}

static void displays_explicit_page_states(void)
{
   expect_page(PAGE_ENABLE, 0, "(PAGE ON) ");
   UT_ASSERT_EQ_UINT(2, ut_attribute_calls);
   UT_ASSERT_EQ_UINT(0x19, ut_attributes[0]);
   UT_ASSERT_EQ_UINT(0x70, ut_attributes[1]);

   expect_page(PAGE_DISABLE, 0, "(PAGE OFF)");
   UT_ASSERT_EQ_UINT(2, ut_attribute_calls);
}

static void displays_the_live_schedule(void)
{
   expect_page(PAGE_USE_HOURS, FALSE, "(PAGE OFF)");
   expect_page(PAGE_USE_HOURS, TRUE, "(PAGE ON) ");
   UT_ASSERT_EQ_UINT(0, ut_attribute_calls);
}

static void ignores_an_unknown_page_mode(void)
{
   reset_page(99, 0);
   utt_ODRADisplayPageInfo();
   UT_ASSERT_EQ_UINT(1, ut_cursor_calls);
   UT_ASSERT_EQ_UINT(0, ut_text_calls);
   UT_ASSERT_EQ_UINT(0, ut_attribute_calls);
}

static const UTTestCase ut_cases[] = {
   {"explicit states", displays_explicit_page_states},
   {"scheduled result", displays_the_live_schedule},
   {"unknown mode", ignores_an_unknown_page_mode}
};
