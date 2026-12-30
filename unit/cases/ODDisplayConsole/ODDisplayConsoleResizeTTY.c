#define UT_CUSTOM_MOCK_realloc
#define UT_CUSTOM_MOCK_st_console_size
#define UT_CUSTOM_MOCK_st_console_resize

static struct st_console_cell original[80 * 25], expanded[125 * 59];
static tODDisplayConsole display;
static unsigned allocations, resizes, expected_width, expected_height;
static uint32_t grid_width, grid_height;
static int fail_size, fail_allocation, fail_resize;

int utm_st_console_size(st_console_t *console, uint32_t *columns, uint32_t *rows)
{
   UT_ASSERT_EQ_PTR(display.console, console);
   *columns = grid_width;
   *rows = grid_height;
   return(fail_size);
}

void *utm_realloc(void *pointer, size_t size)
{
   UT_ASSERT_EQ_PTR(original, pointer);
   UT_ASSERT_EQ_UINT(sizeof(expanded), size);
   ++allocations;
   return(fail_allocation ? NULL : expanded);
}

int utm_st_console_resize(st_console_t *console, uint32_t columns, uint32_t rows)
{
   UT_ASSERT_EQ_PTR(display.console, console);
   UT_ASSERT_EQ_UINT(expected_width, columns);
   UT_ASSERT_EQ_UINT(expected_height, rows);
   ++resizes;
   if(!fail_resize)
   {
      grid_width = columns;
      grid_height = rows;
   }
   return(fail_resize);
}

static void reset_display(void)
{
   display.console = (st_console_t *)1;
   display.width = grid_width = 80;
   display.height = grid_height = 25;
   display.cells = original;
   expected_width = 125;
   expected_height = 59;
   allocations = resizes = 0;
   fail_size = fail_allocation = fail_resize = 0;
}

static void follows_the_frame_stride_and_height(void)
{
   reset_display();
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 80, 25));
   UT_ASSERT_EQ_UINT(0, resizes);
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 125, 59));
   UT_ASSERT_EQ_PTR(expanded, display.cells);
   UT_ASSERT_EQ_UINT(125, display.width);
   UT_ASSERT_EQ_UINT(59, display.height);
   expected_height = 30;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 125, 30));
   UT_ASSERT_EQ_UINT(30, display.height);
   expected_width = 80;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 80, 30));
   UT_ASSERT_EQ_UINT(80, display.width);
   UT_ASSERT_EQ_UINT(3, resizes);
   UT_ASSERT_EQ_UINT(1, allocations);
}

static void accounts_for_the_grid_detected_when_the_tty_opened(void)
{
   reset_display();
   grid_height = 24;
   expected_width = 80;
   expected_height = 25;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 80, 25));
   UT_ASSERT_EQ_UINT(1, resizes);
   grid_width = 72;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 80, 25));
   UT_ASSERT_EQ_UINT(2, resizes);
   UT_ASSERT_EQ_UINT(0, allocations);

   reset_display();
   grid_width = 125;
   grid_height = 59;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 80, 25));
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleResizeTTY(&display, 125, 59));
   UT_ASSERT_EQ_UINT(0, resizes);
   UT_ASSERT_EQ_UINT(1, allocations);
   UT_ASSERT_EQ_UINT(125, display.width);
   UT_ASSERT_EQ_UINT(59, display.height);
}

static void reports_failures_without_losing_the_cell_buffer(void)
{
   reset_display();
   fail_size = 1;
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleResizeTTY(&display, 125, 59));
   UT_ASSERT_EQ_UINT(0, allocations);
   fail_size = 0;
   fail_allocation = 1;
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleResizeTTY(&display, 125, 59));
   UT_ASSERT_EQ_PTR(original, display.cells);
   UT_ASSERT_EQ_UINT(0, resizes);
   fail_allocation = 0;
   fail_resize = 1;
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleResizeTTY(&display, 125, 59));
   UT_ASSERT_EQ_PTR(expanded, display.cells);
   UT_ASSERT_EQ_UINT(80, display.width);
   UT_ASSERT_EQ_UINT(25, display.height);

   reset_display();
   grid_height = 24;
   expected_width = 80;
   expected_height = 25;
   fail_resize = 1;
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleResizeTTY(&display, 80, 25));
   UT_ASSERT_EQ_PTR(original, display.cells);
}

static const UTTestCase ut_cases[] = {
   {"TTY frame growth and shrinkage", follows_the_frame_stride_and_height},
   {"initial TTY grid", accounts_for_the_grid_detected_when_the_tty_opened},
   {"TTY resize failures", reports_failures_without_losing_the_cell_buffer}
};
