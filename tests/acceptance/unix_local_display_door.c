#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "test_support.h"

#include <stdlib.h>
#include <string.h>

static int RunLocalSession(const char *scenario)
{
   tODInputEvent event;

   od_control.od_force_local = TRUE;
   od_control.od_disable &= ~DIS_LOCAL_INPUT;
   od_init();
   OD_TEST_CHECK(od_control.baud == 0);
   OD_TEST_CHECK(od_control.od_com_method == 0);
   if(strcmp(scenario, "local-off") == 0)
   {
      OD_TEST_CHECK(od_control.od_silent_mode);
      od_disp_str("LOCAL-OFF");
      od_exit(0, FALSE);
      return(0);
   }
   if(strcmp(scenario, "local-spawn") == 0)
   {
      const char *args[] = {"sh", "-c",
         "printf CHILD-READY; IFS= read -r line; test \"$line\" = child", NULL};
      OD_TEST_CHECK(od_spawnvpe(P_WAIT, "/bin/sh", args, NULL) == 0);
   }
   od_disp_str("LOCAL-READY");
   od_disp_emu("\x1b[2;1H\x1b[5;31mLOCAL-ONLY:\xb3", FALSE);
   if(strcmp(scenario, "local-close") == 0)
   {
      OD_TEST_CHECK(!od_get_input(&event, 4000, GETIN_NORMAL));
      OD_TEST_CHECK(od_control_get() == NULL);
      return(0);
   }
   OD_TEST_CHECK(od_get_input(&event, 4000, GETIN_NORMAL));
   OD_TEST_CHECK(event.EventType == EVENT_CHARACTER && event.chKeyPress == 'x');
   OD_TEST_CHECK(!event.bFromRemote);
   OD_TEST_CHECK(od_get_input(&event, 4000, GETIN_NORMAL));
   OD_TEST_CHECK(event.EventType == EVENT_EXTENDED_KEY && event.chKeyPress == OD_KEY_UP);
   OD_TEST_CHECK(!event.bFromRemote);
   od_disp_str("LOCAL-KEYS-OK");
   od_sleep(100);
   od_exit(0, FALSE);
   return(0);
}

int main(int argc, char **argv)
{
   OD_TEST_CHECK(argc == 2 || argc == 3);
   if(argc == 3)
   {
      char *options[] = {argv[0], argv[2], NULL};
      OD_TEST_CHECK(strcmp(argv[2], "-SILENT") == 0);
      od_parse_cmd_line(2, options);
      OD_TEST_CHECK(od_control.od_silent_mode);
   }
   od_control.od_disable = DIS_INFOFILE | DIS_NAME_PROMPT | DIS_TIMEOUT |
      DIS_LOCAL_INPUT | DIS_SYSOP_KEYS;
   od_control.od_nocopyright = TRUE;
   od_control.od_noexit = TRUE;
   od_control.user_ansi = TRUE;
   if(strncmp(argv[1], "local", 5) == 0)
      return(RunLocalSession(argv[1]));
   od_control.baud = 38400;
   if(argv[1][0] != '-')
   {
      od_control.od_use_socket = TRUE;
      od_control.od_open_handle = strtoul(argv[1], NULL, 10);
   }
   else
   {
      od_control.od_disable |= DIS_CARRIERDETECT;
   }
   od_init();
   OD_TEST_CHECK(od_control.od_com_method
      == (argv[1][0] == '-' ? COM_STDIO : COM_SOCKET));
   od_disp_str("CALLER-READY");
   fflush(stdout);
   od_disp_emu("\x1b[2;1H\x1b[31mLOCAL-ONLY:\xb3", FALSE);
   OD_TEST_CHECK(od_get_key(TRUE) == 'x');
   od_disp_str("CALLER-DONE");
   od_exit(0, FALSE);
   return(0);
}
