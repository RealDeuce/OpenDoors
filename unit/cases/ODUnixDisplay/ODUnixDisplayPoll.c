#define UT_CUSTOM_MOCK_ODDisplayConsoleReadKey
#define UT_CUSTOM_MOCK_ODUnixDisplayStop

static int ut_keys, ut_result;
static unsigned ut_reads, ut_stops;

int utm_ODDisplayConsoleReadKey(tODDisplayConsole *console, unsigned short *key)
{
   UT_ASSERT_EQ_PTR(pLocalConsole, console);
   ++ut_reads;
   *key = 'x';
   if(ut_keys-- > 0)
      return(1);
   return(ut_result);
}

void utm_ODUnixDisplayStop(void)
{
   ++ut_stops;
   pLocalConsole = NULL;
   bDisplayAttempted = 0;
}

static void discards_remote_display_keys_and_handles_close(void)
{
   pLocalConsole = NULL;
   utt_ODUnixDisplayPoll();
   pLocalConsole = (tODDisplayConsole *)1;
   bInteractiveDisplay = 1;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(0, ut_reads);
   bInteractiveDisplay = 0;
   ut_keys = 2;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(3, ut_reads);
   UT_ASSERT_EQ_UINT(0, ut_stops);
   ut_result = -1;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(1, ut_stops);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);
}

static const UTTestCase ut_cases[] = {
   {"output-only display polling", discards_remote_display_keys_and_handles_close}
};
