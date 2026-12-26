#define UT_CUSTOM_MOCK_ODStdioEOF
#define UT_CUSTOM_MOCK_ODInputPending
static BOOL ut_eof, ut_pending;
BOOL utm_ODStdioEOF(void) { return ut_eof; }
BOOL utm_ODInputPending(void) { return ut_pending; }

static void stream_exhausted(void)
{
   UT_ASSERT(!utt_ODInputExhausted());
   ut_eof = ut_pending = TRUE;
   UT_ASSERT(!utt_ODInputExhausted());
   ut_pending = FALSE;
   UT_ASSERT(utt_ODInputExhausted());
}

static const UTTestCase ut_cases[] = {
   {"stream and buffers", stream_exhausted}
};
