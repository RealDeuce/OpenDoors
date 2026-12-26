#include <time.h>
#include <unistd.h>

#include "acceptance/test_support.h"
#include "ODCore.h"
#include "ODGen.h"
#include "ODInQue.h"
#include "ODKrnl.h"
#include "ODInEx.h"

/* Only this static test replaces clock_gettime. Keep civil time separate.
 * The child's marker advances the session clock once per launch. */
static time_t elapsed, baseline;
#define MARKER "spawn-time.marker"
int clock_gettime(clockid_t clock_id, struct timespec *value)
{
   value->tv_nsec = 0;
   value->tv_sec = 100;
   if(clock_id == CLOCK_MONOTONIC)
   {
      value->tv_sec += baseline;
      if(elapsed && access(MARKER, F_OK) == 0) value->tv_sec += elapsed;
   }
   return 0;
}

static int CheckWait(int seconds, int first, int balance, int next)
{
   const char *args[] = {"sh", "-c", ": > " MARKER, NULL};
   remove(MARKER);
   elapsed = seconds;
   nNextTimeDeductTime = baseline + first;
   od_control.user_timelimit = 20;
   OD_TEST_CHECK(od_spawnvpe(P_WAIT, "/bin/sh", args, NULL) == 0);
   {
      DWORD observed;
      ODSessionTimeGet(&observed, NULL);
      OD_TEST_CHECK((time_t)observed == baseline + seconds);
   }
   OD_TEST_CHECK(od_control.user_timelimit == balance);
   od_kernel();
   OD_TEST_CHECK(od_control.user_timelimit == balance);
   OD_TEST_CHECK(nNextTimeDeductTime == baseline + next);
   baseline += seconds;
   OD_TEST_CHECK(remove(MARKER) == 0);
   return(0);
}

int main(void)
{
   ODTestConfigureLocal();
   od_init();
   OD_TEST_CHECK(CheckWait(59, 60, 20, 60) == 0);
   OD_TEST_CHECK(CheckWait(60, 60, 19, 120) == 0);
   OD_TEST_CHECK(CheckWait(120, 60, 18, 180) == 0);
   bLauncherSession = bLauncherDeadlineSet = TRUE;
   OD_TEST_CHECK(CheckWait(75, 15, 18, 135) == 0);
   od_control.od_spawn_freeze_time = TRUE;
   OD_TEST_CHECK(CheckWait(120, 15, 20, 135) == 0);
   od_control.od_spawn_freeze_time = FALSE;
   bIsShell = TRUE;
   OD_TEST_CHECK(CheckWait(120, 15, 20, 135) == 0);
   bIsShell = bLauncherSession = bLauncherDeadlineSet = FALSE;
   od_exit(0, FALSE);
   return(0);
}
