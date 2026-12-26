#define UT_CUSTOM_MOCK_ODGetInputBuffered
#define UT_CUSTOM_MOCK_ODInQueueWaiting
static BOOL ut_buffered, ut_waiting;
BOOL utm_ODGetInputBuffered(void) { return ut_buffered; }
BOOL utm_ODInQueueWaiting(tODInQueueHandle queue)
{
   UT_ASSERT(queue == hODInputQueue);
   return ut_waiting;
}

static void waits_for_both_buffers(void)
{
   UT_ASSERT(!utt_ODInputPending());
   ut_waiting = TRUE;
   UT_ASSERT(utt_ODInputPending());
   ut_waiting = FALSE;
   ut_buffered = TRUE;
   UT_ASSERT(utt_ODInputPending());
   ut_buffered = FALSE;
   bindingPending = TRUE;
   UT_ASSERT(utt_ODInputPending());
   bindingPending = FALSE;
   UT_ASSERT(!utt_ODInputPending());
}

static const UTTestCase ut_cases[] = {
   {"stream and buffers", waits_for_both_buffers}
};
