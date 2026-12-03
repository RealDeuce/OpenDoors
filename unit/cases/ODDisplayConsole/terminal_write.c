#define UT_CUSTOM_MOCK_fwrite
#define UT_CUSTOM_MOCK_fflush

static const char ut_text[] = "text";
static int ut_short_write, ut_flush_error;
static unsigned ut_flushes;

size_t utm_fwrite(const void *buffer, size_t size, size_t count, FILE *stream)
{
   UT_ASSERT_EQ_PTR(ut_text, buffer);
   UT_ASSERT_EQ_UINT(1, size);
   UT_ASSERT_EQ_UINT(sizeof(ut_text), count);
   UT_ASSERT_EQ_PTR(stdout, stream);
   return(count - ut_short_write);
}

int utm_fflush(FILE *stream)
{
   UT_ASSERT_EQ_PTR(stdout, stream);
   ++ut_flushes;
   return(ut_flush_error);
}

static void reports_write_and_flush_failures(void)
{
   UT_ASSERT_EQ_INT(0, utt_terminal_write(stdout, ut_text, sizeof(ut_text)));
   ut_flush_error = EOF;
   UT_ASSERT_EQ_INT(EIO, utt_terminal_write(stdout, ut_text, sizeof(ut_text)));
   ut_short_write = 1;
   UT_ASSERT_EQ_INT(EIO, utt_terminal_write(stdout, ut_text, sizeof(ut_text)));
   UT_ASSERT_EQ_UINT(2, ut_flushes);
}

static const UTTestCase ut_cases[] = {
   {"terminal write errors", reports_write_and_flush_failures}
};
