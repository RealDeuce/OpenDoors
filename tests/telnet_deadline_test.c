#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "acceptance/test_support.h"

/* Only this statically linked test controls the clock. Advance both clocks
 * during decoding, with a real socket still readable at the deadline. */
static int sockets[2];
static unsigned milliseconds, received, expire_at;
static unsigned polls, inject_at;
static BYTE wire[4096];
static size_t length;
static ssize_t written;

int clock_gettime(clockid_t id, struct timespec *value)
{
   (void)id;
   value->tv_sec = 100 + milliseconds / 1000;
   value->tv_nsec = (milliseconds % 1000) * 1000000L;
   return(0);
}

ssize_t recv(int fd, void *buffer, size_t size, int flags)
{
   ssize_t n = recvfrom(fd, buffer, size, flags, NULL, NULL);
   if(fd == sockets[0] && n > 0 && !(flags & MSG_PEEK))
   {
      ++received;
      if(received == expire_at) milliseconds += 10;
   }
   return(n);
}

static void Inject(void)
{
   if(++polls == inject_at)
      written = write(sockets[1], wire, length);
}

static int CheckExpiry(BOOL absolute, unsigned poll, size_t size)
{
   tODInputEvent event;
   DWORD seconds;
   WORD ms;
   BOOL result;
   memset(wire, 'x', size);
   wire[0] = 255;
   wire[1] = 250;
   wire[size - 3] = 255;
   wire[size - 2] = 240;
   wire[size - 1] = 'K';
   length = size;
   written = 0;
   polls = received = 0;
   inject_at = poll;
   expire_at = 8;
   od_get_time(&seconds, &ms);
   od_control.od_ker_exec = Inject;
   result = absolute ? od_get_input_until(&event, seconds, ms + 10, GETIN_RAW)
                     : od_get_input(&event, 10, GETIN_RAW);
   od_control.od_ker_exec = NULL;
   OD_TEST_CHECK(written == (ssize_t)length);
   OD_TEST_CHECK(!result);
   if(size == sizeof(wire)) OD_TEST_CHECK(received < size);
   OD_TEST_CHECK(od_get_input(&event, OD_NO_TIMEOUT, GETIN_RAW));
   OD_TEST_CHECK(event.chKeyPress == 'K' && event.bFromRemote);
   OD_TEST_CHECK(!od_get_input(&event, 0, GETIN_RAW));
   return(0);
}

int main(void)
{
   tODInputEvent event;
   FILE *drop;
   OD_TEST_CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
   drop = fopen("door32.sys", "w");
   OD_TEST_CHECK(drop != NULL);
   fprintf(drop, "2\n%d\n38400\nAcceptance\n17\nFixture Caller\nAlias\n42\n60\n1\n3\n",
      sockets[0]);
   OD_TEST_CHECK(fclose(drop) == 0);
   strcpy(od_control.info_path, "door32.sys");
   od_control.od_disable = DIS_NAME_PROMPT | DIS_CARRIERDETECT |
      DIS_TIMEOUT | DIS_BPS_SETTING | DIS_LOCAL_INPUT;
   od_control.od_silent_mode = od_control.od_nocopyright = od_control.od_noexit = TRUE;
   od_control.od_errorlevel[ERRORLEVEL_CRITICAL] = 97;
   od_init();
   OD_TEST_CHECK(od_control.od_info_type == DOOR32SYS);
   OD_TEST_CHECK(CheckExpiry(TRUE, 2, sizeof(wire)) == 0);
   OD_TEST_CHECK(CheckExpiry(FALSE, 1, sizeof(wire)) == 0);
   OD_TEST_CHECK(CheckExpiry(TRUE, 2, 12) == 0);
   OD_TEST_CHECK(CheckExpiry(FALSE, 2, 12) == 0);
   OD_TEST_CHECK(write(sockets[1], "\377\373", 2) == 2);
   OD_TEST_CHECK(!od_get_input(&event, 0, GETIN_RAW));
   OD_TEST_CHECK(write(sockets[1], "\001A", 2) == 2);
   OD_TEST_CHECK(od_get_input(&event, 0, GETIN_RAW) && event.chKeyPress == 'A');
   od_exit(0, FALSE);
   close(sockets[1]);
   remove("door32.sys");
   return(0);
}
