#define UT_CUSTOM_MOCK_sigpending
#define UT_CUSTOM_MOCK_sigismember
static int ut_pending_result, ut_present;
static unsigned ut_waits;
static BOOL ut_wait_failed;

int utm_sigpending(sigset_t *set)
{
   UT_ASSERT_NOT_NULL(set);
   return ut_pending_result;
}
int utm_sigismember(const sigset_t *set, int signo)
{
   UT_ASSERT_NOT_NULL(set);
   UT_ASSERT_EQ_INT(SIGHUP, signo);
   return ut_present;
}

#ifdef __APPLE__
#define UT_CUSTOM_MOCK_sigwait
int utm_sigwait(const sigset_t *set, int *signo)
{
   UT_ASSERT_EQ_PTR(&HangupMask, set);
   *signo = SIGHUP;
   ++ut_waits;
   return ut_wait_failed ? 1 : 0;
}
#else
#define UT_CUSTOM_MOCK_sigtimedwait
int utm_sigtimedwait(const sigset_t *set, siginfo_t *info,
   const struct timespec *timeout)
{
   UT_ASSERT_EQ_PTR(&HangupMask, set);
   UT_ASSERT_NULL(info);
   UT_ASSERT_EQ_INT(0, timeout->tv_sec);
   UT_ASSERT_EQ_INT(0, timeout->tv_nsec);
   ++ut_waits;
   return ut_wait_failed ? -1 : SIGHUP;
}
#endif

static void consumes_only_the_detected_hangup(void)
{
   bRestoreHangup = TRUE;
   ut_pending_result = -1;
   UT_ASSERT(!utt_ODKrnlHangupPending());
   ut_pending_result = 0;
   UT_ASSERT(!utt_ODKrnlHangupPending());
   ut_present = 1;
   bRestoreHangup = FALSE;
   UT_ASSERT(utt_ODKrnlHangupPending());
   UT_ASSERT_EQ_UINT(0, ut_waits);
   bRestoreHangup = TRUE;
   ut_wait_failed = TRUE;
   UT_ASSERT(!utt_ODKrnlHangupPending());
   UT_ASSERT_EQ_UINT(1, ut_waits);
   ut_wait_failed = FALSE;
   ut_waits = 0;
   UT_ASSERT(utt_ODKrnlHangupPending());
   UT_ASSERT_EQ_UINT(1, ut_waits);
   ut_present = 0;
   UT_ASSERT(utt_ODKrnlHangupPending());
   ut_present = 1;
   UT_ASSERT(utt_ODKrnlHangupPending());
   UT_ASSERT_EQ_UINT(1, ut_waits);
}

static const UTTestCase ut_cases[] = {
   {"carrier hangup", consumes_only_the_detected_hangup}
};
