#define UT_CUSTOM_MOCK_st_console_destroy
#define UT_CUSTOM_MOCK_terminal_write
#define UT_CUSTOM_MOCK_terminal_flush
#define UT_CUSTOM_MOCK_close
#define UT_CUSTOM_MOCK_free

static tODDisplayConsole ut_display = {.console = (st_console_t *)1};
static tODTerminalOutput ut_terminal;
static size_t ut_reset_prefix;
static unsigned ut_destroyed, ut_newlines, ut_flushes, ut_closes, ut_frees;

void utm_st_console_destroy(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_display.console, console);
   if(ut_display.terminal != NULL)
   {
      UT_ASSERT_EQ_UINT(ut_reset_prefix, ut_terminal.length);
      UT_ASSERT_EQ_UINT(0, ut_terminal.offset);
      if(ut_reset_prefix)
         UT_ASSERT_EQ_INT(24, ut_terminal.bytes[0]);
   }
   ++ut_destroyed;
}

int utm_terminal_write(void *terminal, const void *text, size_t size)
{
   const char *bytes = text;
   UT_ASSERT_EQ_PTR(&ut_terminal, terminal);
   UT_ASSERT_EQ_UINT(2, size);
   UT_ASSERT_EQ_INT('\r', bytes[0]);
   UT_ASSERT_EQ_INT('\n', bytes[1]);
   ++ut_newlines;
   return(0);
}

int utm_terminal_flush(tODTerminalOutput *terminal)
{
   UT_ASSERT_EQ_PTR(&ut_terminal, terminal);
   UT_ASSERT(ut_destroyed > 0);
   ++ut_flushes;
   return(1);
}

int utm_close(int fd)
{
   UT_ASSERT_EQ_INT(7, fd);
   UT_ASSERT_EQ_UINT(ut_closes + 1, ut_flushes);
   ++ut_closes;
   return(0);
}

void utm_free(void *pointer)
{
   UT_ASSERT(pointer == &ut_display || pointer == &ut_terminal);
   ++ut_frees;
}

static void attempts_terminal_cleanup_without_waiting_for_output(void)
{
   utt_ODDisplayConsoleClose(&ut_display, 0);
   UT_ASSERT_EQ_UINT(0, ut_flushes);
   UT_ASSERT_EQ_UINT(0, ut_closes);
   UT_ASSERT_EQ_UINT(1, ut_frees);

   ut_display.terminal = &ut_terminal;
   ut_terminal.fd = 7;
   ut_terminal.length = 29;
   ut_terminal.offset = 12;
   ut_reset_prefix = 1;
   utt_ODDisplayConsoleClose(&ut_display, 1);
   UT_ASSERT_EQ_UINT(1, ut_newlines);
   UT_ASSERT_EQ_UINT(1, ut_closes);

   ut_reset_prefix = 0;
   utt_ODDisplayConsoleClose(&ut_display, 0);
   UT_ASSERT_EQ_UINT(1, ut_newlines);
   UT_ASSERT_EQ_UINT(2, ut_closes);
   UT_ASSERT_EQ_UINT(3, ut_destroyed);
   UT_ASSERT_EQ_UINT(5, ut_frees);
}

static const UTTestCase ut_cases[] = {
   {"best-effort terminal cleanup", attempts_terminal_cleanup_without_waiting_for_output}
};
