int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_st_console_destroy
#define UT_CUSTOM_MOCK_terminal_write
static st_console_t *const ut_console = (st_console_t *)1;
static unsigned ut_destroyed, ut_resets;

void utm_st_console_destroy(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   ++ut_destroyed;
}

int utm_terminal_write(void *stream, const void *text, size_t size)
{
   UT_ASSERT_EQ_PTR(stdout, stream);
   UT_ASSERT(strcmp("\033[0m\033[?25h\r\n", text) == 0);
   UT_ASSERT_EQ_UINT(sizeof("\033[0m\033[?25h\r\n") - 1, size);
   ++ut_resets;
   return(0);
}

static void resets_only_the_output_only_terminal(void)
{
   utt_ODDisplayConsoleClose(ut_console, 0);
   UT_ASSERT_EQ_UINT(0, ut_resets);
   utt_ODDisplayConsoleClose(ut_console, 1);
   UT_ASSERT_EQ_UINT(1, ut_resets);
   UT_ASSERT_EQ_UINT(2, ut_destroyed);
}

static const UTTestCase ut_cases[] = {
   {"terminal cleanup", resets_only_the_output_only_terminal}
};
