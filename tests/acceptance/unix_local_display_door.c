#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "test_support.h"

#include <stdlib.h>

int main(int argc, char **argv)
{
   OD_TEST_CHECK(argc == 2);
   od_control.od_disable = DIS_INFOFILE | DIS_NAME_PROMPT | DIS_TIMEOUT |
      DIS_LOCAL_INPUT | DIS_SYSOP_KEYS;
   od_control.od_nocopyright = TRUE;
   od_control.od_noexit = TRUE;
   od_control.user_ansi = TRUE;
   od_control.baud = 38400;
   if(argv[1][0] != '-')
   {
      od_control.od_use_socket = TRUE;
      od_control.od_open_handle = strtoul(argv[1], NULL, 10);
   }
   else
   {
      od_control.od_force_local = TRUE;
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
