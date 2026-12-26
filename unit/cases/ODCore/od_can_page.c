#define UT_CUSTOM_MOCK_time
#define UT_CUSTOM_MOCK_localtime
static struct tm ut_time_block;
static BOOL ut_localtime_fails;
time_t utm_time(time_t *storage)
{
   UT_ASSERT(storage == NULL);
   return (time_t)123;
}

struct tm *utm_localtime(const time_t *value)
{
   UT_ASSERT(value != NULL && *value == (time_t)123);
   return ut_localtime_fails ? NULL : &ut_time_block;
}

static void set_minute(INT minute)
{
   ut_time_block.tm_hour = minute / 60;
   ut_time_block.tm_min = minute % 60;
}

static BOOL run_window(INT start, INT end, INT minute, INT policy)
{
   ut_localtime_fails = FALSE;
   od_control.od_pagestartmin = start;
   od_control.od_pageendmin = end;
   od_control.od_okaytopage = policy;
   set_minute(minute);
   return !utt_od_can_page();
}

static void daytime_windows_cover_before_inside_and_after(void)
{
   UT_ASSERT_EQ_INT(TRUE, run_window(100, 200, 50, PAGE_USE_HOURS));
   UT_ASSERT_EQ_INT(FALSE, run_window(100, 200, 150, PAGE_USE_HOURS));
   UT_ASSERT_EQ_INT(TRUE, run_window(100, 200, 250, PAGE_USE_HOURS));
}

static void overnight_windows_cover_both_allowed_sides_and_the_gap(void)
{
   UT_ASSERT_EQ_INT(FALSE, run_window(200, 100, 50, PAGE_USE_HOURS));
   UT_ASSERT_EQ_INT(TRUE, run_window(200, 100, 150, PAGE_USE_HOURS));
   UT_ASSERT_EQ_INT(FALSE, run_window(200, 100, 250, PAGE_USE_HOURS));
}

static void explicit_page_policy_overrides_or_disables_hours(void)
{
   UT_ASSERT_EQ_INT(FALSE, run_window(100, 200, 50, PAGE_ENABLE));
   UT_ASSERT_EQ_INT(TRUE, run_window(100, 100, 100, PAGE_DISABLE));
   UT_ASSERT_EQ_INT(FALSE, run_window(100, 100, 100, PAGE_USE_HOURS));
}

static void boundaries(void)
{
   UT_ASSERT(!run_window(100,200,100,PAGE_USE_HOURS));
   UT_ASSERT(run_window(100,200,200,PAGE_USE_HOURS));
   UT_ASSERT(!run_window(1380,60,1380,PAGE_USE_HOURS));
   UT_ASSERT(!run_window(1380,60,0,PAGE_USE_HOURS));
   UT_ASSERT(run_window(1380,60,60,PAGE_USE_HOURS));
   ut_localtime_fails = TRUE;
   UT_ASSERT(!utt_od_can_page());
   od_control.od_okaytopage = PAGE_ENABLE;
   UT_ASSERT(utt_od_can_page());
}
static const UTTestCase ut_cases[] = {
   {"daytime hours", daytime_windows_cover_before_inside_and_after},
   {"overnight hours", overnight_windows_cover_both_allowed_sides_and_the_gap},
   {"page policy", explicit_page_policy_overrides_or_disables_hours},
   {"opening, closing and clock failure",boundaries}
};
