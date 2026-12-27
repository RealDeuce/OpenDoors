#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "test_support.h"

static unsigned long polls;
static unsigned exits;

static void count_poll(void) { ++polls; }
static void count_exit(void) { ++exits; }

int main(int argc, char **argv)
{
   int fd[2];
   FILE *drop;
   tODInputEvent event;
   DWORD seconds;
   WORD ms;
   BOOL manual, tribbs, numbered, local, serial, disconnect;

   OD_TEST_CHECK(argc == 2);
   numbered = !strncmp(argv[1], "numbered", 8);
   disconnect = !strcmp(argv[1], "serial_disconnect");
   serial = disconnect || !strcmp(argv[1], "serial");
   local = serial || !strcmp(argv[1], "numbered_local");
   tribbs = numbered || strcmp(argv[1], "tribbs") == 0;
   manual = strcmp(argv[1], "manual") == 0;
   OD_TEST_CHECK(pipe(fd) == 0);
   if(serial)
   {
      drop = fopen("door32.sys", "w");
      OD_TEST_CHECK(drop != NULL);
      fprintf(drop, "1\n%d\n0\nTest BBS\n17\nFixture Caller\nAlias\n42\n60\n0\n3\n", fd[0]);
      OD_TEST_CHECK(fclose(drop) == 0);
      strcpy(od_control.info_path, "door32.sys");
   }
   else
   {
      OD_TEST_CHECK(dup2(fd[0], STDIN_FILENO) == STDIN_FILENO);
      if(fd[0] != STDIN_FILENO) close(fd[0]);
      drop = fopen(tribbs ? "tribbs.sys" : "pipe.drp", "w");
      OD_TEST_CHECK(drop != NULL);
      if(tribbs)
      {
         fprintf(drop, "17\nFixture Caller\nsecret\n42\nY\nY\n60\n555-1212\nTest Lab\n"
            "01/02/90\n3\n%d\n0\n0\nN\nY\nFixture BBS\nTest Sysop\nAlias\nN\n", numbered ? 2 : 0);
         strcpy(od_control.info_path, "tribbs.sys");
      }
      else
         fprintf(drop, "1.0\nstdio\n\nCaller\nkey\n80\n25\nY\nN\n1.332\n\n"
            "IBM437\nen-US\nFixture BBS\nTest Board\nTest Sysop\n90\n1\nN\n");
      OD_TEST_CHECK(fclose(drop) == 0);
   }
   od_control.od_disable = DIS_NAME_PROMPT | DIS_TIMEOUT | DIS_BPS_SETTING
      | DIS_LOCAL_INPUT;
   if(local) od_control.od_disable |= DIS_REMOTE_STDIO;
   if(disconnect) od_control.od_disable |= OD_EOF_DISCONNECT | DIS_CARRIERDETECT;
   if(manual) od_control.od_disable |= DIS_CARRIERDETECT;
   od_control.od_silent_mode = TRUE;
   od_control.od_nocopyright = TRUE;
   od_control.od_noexit = TRUE;
   od_control.od_errorlevel[ERRORLEVEL_CRITICAL] = 97;
   od_control.od_ker_exec = count_poll;
   od_control.od_before_exit = count_exit;
   od_init();
   OD_TEST_CHECK(od_control.od_info_type == (serial ? DOOR32SYS : tribbs ? TRIBBSSYS : BBSDEVDRP));
   OD_TEST_CHECK(od_control.od_com_method == COM_STDIO);
   if(serial)
   {
      OD_TEST_CHECK(!strcmp(od_control.user_name, "Fixture Caller"));
      OD_TEST_CHECK(od_control.od_node == 3 && od_control.od_force_local);
      OD_TEST_CHECK(od_control.od_open_handle == (DWORD_PTR)fd[0]);
   }
   if(tribbs)
   {
      OD_TEST_CHECK(!strcmp(od_control.user_name, "Fixture Caller"));
      OD_TEST_CHECK(od_control.od_node == 3 && od_control.port == (numbered ? 1 : -1));
      OD_TEST_CHECK(!!od_control.od_force_local == (!numbered || local));
   }
   OD_TEST_CHECK(od_carrier());
   OD_TEST_CHECK(write(fd[1], "\0yX", 3) == 3);
   close(fd[1]);
   OD_TEST_CHECK(od_get_answer("YN") == 'Y');
   OD_TEST_CHECK(od_get_input(&event, 200, GETIN_NORMAL));
   OD_TEST_CHECK(event.bFromRemote && event.chKeyPress == 'X');
   OD_TEST_CHECK(exits == 0);
   polls = 0;
   OD_TEST_CHECK(!od_get_input(&event, 100, GETIN_RAW));
   OD_TEST_CHECK(polls < 10);
   if(serial)
   {
      int i, values[3];
      OD_TEST_CHECK(exits == (unsigned)disconnect);
      if(!disconnect) od_exit(0, FALSE);
      OD_TEST_CHECK(fcntl(fd[0], F_GETFD) >= 0);
      close(fd[0]);
      drop = fopen("door32.sys", "r");
      OD_TEST_CHECK(drop != NULL);
      for(i = 0; i < 3; ++i) OD_TEST_CHECK(fscanf(drop, "%d", &values[i]) == 1);
      OD_TEST_CHECK(values[0] == 1 && values[1] == fd[0] && values[2] == 0);
      fclose(drop);
      remove("door32.sys");
      return 0;
   }
   if(tribbs)
   {
      char line[80];
      int i;
      if(numbered && !local)
      {
         OD_TEST_CHECK(exits == 1);
         remove("tribbs.sys");
         return 0;
      }
      OD_TEST_CHECK(od_control.od_force_local && od_control.od_node == 3);
      OD_TEST_CHECK(od_control.baud == 1 && od_control.od_connect_speed == 0);
      OD_TEST_CHECK(exits == 0);
      od_exit(0, FALSE);
      drop = fopen("tribbs.sys", "r");
      OD_TEST_CHECK(drop != NULL);
      for(i = 0; i < 14; ++i)
      {
         OD_TEST_CHECK(fgets(line, sizeof line, drop) != NULL);
         if(i == 11) OD_TEST_CHECK(atoi(line) == (numbered ? 2 : 0));
      }
      OD_TEST_CHECK(strcmp(line, "0\n") == 0);
      fclose(drop);
      remove("tribbs.sys");
      return 0;
   }
   if(manual)
   {
      OD_TEST_CHECK(!od_carrier() && exits == 0);
      od_get_time(&seconds, &ms);
      polls = 0;
      OD_TEST_CHECK(!od_get_input_until(&event, seconds + 1, ms, GETIN_NORMAL));
      OD_TEST_CHECK(polls < 10);
      OD_TEST_CHECK(od_get_key(TRUE) == 0);
      OD_TEST_CHECK(od_get_answer("YN") == 0);
      OD_TEST_CHECK(exits == 0);
      od_exit(0, FALSE);
   }
   OD_TEST_CHECK(exits == 1);
   return 0;
}
