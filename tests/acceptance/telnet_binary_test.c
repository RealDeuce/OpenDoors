#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "test_support.h"

int main(int argc, char **argv)
{
   char *args[] = {"door", "-TELNETBINARY", "TX"};
   int fd[2];
   int rate = argc == 2 ? atoi(argv[1]) : 38400;
   FILE *drop;
   BOOL rx, tx, reported;
   tODInputEvent event;
   static const BYTE offer[] = {255, 251, 5, 'A'};
   /* STATUS IS DO BINARY, followed by WONT STATUS and a data byte. */
   static const BYTE reply[] = {
      255, 250, 5, 0, 253, 0, 255, 240, 255, 252, 5, 'B'
   };

   OD_TEST_CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, fd) == 0);
   drop = fopen("door32.sys", "w");
   OD_TEST_CHECK(drop != NULL);
   fprintf(drop, "2\n%d\n%d\nAcceptance\n17\nFixture Caller\nAlias\n42\n60\n1\n3\n",
      fd[0], rate);
   OD_TEST_CHECK(fclose(drop) == 0);
   strcpy(od_control.info_path, "door32.sys");
   od_control.od_disable = DIS_NAME_PROMPT | DIS_CARRIERDETECT |
      DIS_TIMEOUT | DIS_BPS_SETTING | DIS_LOCAL_INPUT;
   od_control.od_silent_mode = TRUE;
   od_control.od_nocopyright = TRUE;
   od_control.od_noexit = TRUE;
   od_control.od_errorlevel[ERRORLEVEL_CRITICAL] = 97;

   OD_TEST_CHECK(!od_get_telnet_binary(&rx, &tx, &reported));
   OD_TEST_CHECK(od_control.od_error == ERR_GENERALFAILURE);
   od_parse_cmd_line(3, args);
   OD_TEST_CHECK(od_set_telnet_binary_fallback(TRUE, FALSE));
   od_init();
   OD_TEST_CHECK(od_control.od_info_type == DOOR32SYS);
   OD_TEST_CHECK(od_get_telnet_binary(&rx, &tx, &reported));
   OD_TEST_CHECK(rx && !tx && !reported);

   OD_TEST_CHECK(write(fd[1], offer, sizeof(offer)) == sizeof(offer));
   OD_TEST_CHECK(od_get_input(&event, 1000, GETIN_RAW) && event.chKeyPress == 'A');
   OD_TEST_CHECK(!od_control.od_force_local && od_control.baud == (DWORD)(rate ? rate : 1));
   OD_TEST_CHECK(od_get_telnet_binary(&rx, &tx, &reported));
   OD_TEST_CHECK(rx && !tx && !reported);

   OD_TEST_CHECK(write(fd[1], reply, sizeof(reply)) == sizeof(reply));
   OD_TEST_CHECK(od_get_input(&event, 1000, GETIN_RAW) && event.chKeyPress == 'B');
   OD_TEST_CHECK(od_get_telnet_binary(&rx, &tx, &reported));
   OD_TEST_CHECK(!rx && tx && reported);
   /* The peer can finish sending before the application processes its
    * last command. Force the kernel to observe FIN between reads. */
   od_control.od_disable &= ~DIS_CARRIERDETECT;
   OD_TEST_CHECK(write(fd[1], "xq", 2) == 2);
   OD_TEST_CHECK(shutdown(fd[1], SHUT_WR) == 0);
   od_kernel();
   od_kernel();
   OD_TEST_CHECK(!od_get_exit_info());
   OD_TEST_CHECK(od_get_input(&event, 1000, GETIN_RAW) && event.chKeyPress == 'x');
   od_kernel();
   OD_TEST_CHECK(od_get_input(&event, 1000, GETIN_RAW) && event.chKeyPress == 'q');
   od_set_input_pending(TRUE);
   od_kernel();
   OD_TEST_CHECK(!od_get_exit_info());
   od_set_input_pending(FALSE);
   od_kernel();
   OD_TEST_CHECK(od_get_exit_info() && od_get_exit_info()->reason == OD_EXIT_CARRIER_LOST);
   OD_TEST_CHECK(!od_get_telnet_binary(&rx, &tx, &reported));
   OD_TEST_CHECK(od_control.od_error == ERR_GENERALFAILURE);
   close(fd[1]);
   remove("door32.sys");
   return(0);
}
