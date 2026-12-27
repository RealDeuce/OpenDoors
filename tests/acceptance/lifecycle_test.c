#include "test_support.h"

static int before_exit_calls;
static const tODExitInfo *observed;
static int kernel_exit_calls;
static int sleep_kernel_calls;

static void ODCALLBACK BeforeExit(void)
{
   if(od_get_writeback_info(NULL,NULL,NULL) != -1) ++before_exit_calls;
   if(od_get_writeback_info(NULL, NULL, NULL) != -1) ++before_exit_calls;
   observed = od_get_exit_info();
   ++before_exit_calls;
   od_control.od_noexit = TRUE;
}

static void ODCALLBACK KernelExit(void)
{
   ++kernel_exit_calls;
   od_control.od_ker_exec = NULL;
   od_exit(23, FALSE);
}

static void ODCALLBACK CountSleepKernel(void)
{
   ++sleep_kernel_calls;
}

int main(int argc, char **argv)
{
   tODInputEvent event;
   char input[16];
#if defined(ODPLAT_WIN32) || defined(ODPLAT_NIX)
   BOOL rx, tx, reported;
   OD_TEST_CHECK(od_set_telnet_binary_fallback(TRUE, FALSE));
#endif

   OD_TEST_CHECK(od_get_exit_info() == NULL);
   OD_TEST_CHECK(!od_set_door_time_limit(60, 0));
   OD_TEST_CHECK(!od_set_silent(TRUE));
   ODTestConfigureLocal();
   strcpy(od_control.od_prog_name, "Acceptance Door");
   strcpy(od_control.od_prog_version, "1.0");
   od_control.od_before_exit = BeforeExit;
   od_control.user_screenwidth = 100;
   od_control.user_screen_length = 30;

   {
      char path[161], copy[161];
      memset(path, 'x', sizeof(path) - 1);
      path[sizeof(path) - 1] = 0;
      OD_TEST_CHECK(od_set_dropfile_path(path));
      path[0] = 'y';
      OD_TEST_CHECK(!od_control.info_path[0]);
      OD_TEST_CHECK(od_get_dropfile_path(NULL, 0) == sizeof(copy));
      OD_TEST_CHECK(od_get_dropfile_path(copy, sizeof(copy)) == sizeof(copy));
      OD_TEST_CHECK(copy[0] == 'x' && strcmp(copy+1, path+1) == 0);
      OD_TEST_CHECK(od_set_dropfile_path(NULL));
      strcpy(od_control.info_path, "legacy");
      OD_TEST_CHECK(od_get_dropfile_path(copy, sizeof(copy)) == 7);
      OD_TEST_CHECK(strcmp(copy, "legacy") == 0);
      od_control.info_path[0] = 0;
   }
   OD_TEST_CHECK(od_set_port(0));
   OD_TEST_CHECK(od_control.port == 0);
   od_control.user_security = 23;
   od_control.user_ansi = od_control.user_avatar = TRUE;
   od_control.user_rip = FALSE;
   OD_TEST_CHECK(od_set_overrides(OD_OVERRIDE_SECURITY | OD_OVERRIDE_GRAPHICS
      | OD_OVERRIDE_COLUMNS | OD_OVERRIDE_ROWS));
   od_control.user_screenwidth = 80;
   od_control.user_screen_length = 25;
   od_control.user_avatar = FALSE;
   od_control.user_security = 1;
   od_init();
   OD_TEST_CHECK(od_control.user_security == 23);
   OD_TEST_CHECK(od_control.user_ansi && od_control.user_avatar && !od_control.user_rip);
   OD_TEST_CHECK(!od_set_dropfile_path("late"));
   OD_TEST_CHECK(!od_set_overrides(OD_OVERRIDE_SECURITY));
   od_control.od_error = ERR_NONE;
#if defined(ODPLAT_WIN32) || defined(ODPLAT_NIX)
   OD_TEST_CHECK(!od_set_telnet_binary_fallback(FALSE, TRUE));
   OD_TEST_CHECK(od_control.od_error == ERR_GENERALFAILURE);
   OD_TEST_CHECK(!od_get_telnet_binary(&rx, &tx, &reported));
   OD_TEST_CHECK(od_control.od_error == ERR_UNSUPPORTED);
   od_control.od_error = ERR_NONE;
#endif

   OD_TEST_CHECK(od_control.od_info_type == NO_DOOR_FILE);
   OD_TEST_CHECK(od_control.od_force_local == TRUE);
   OD_TEST_CHECK(od_control.od_node == 0);
#ifdef ODPLAT_WIN32
   /* ODTestConfigureLocal() explicitly requests silent mode. Windows
    * preserves that request and must not attach to or allocate a console. */
   OD_TEST_CHECK(od_control.od_silent_mode == TRUE);
#else
   OD_TEST_CHECK(od_control.od_silent_mode == FALSE);
#endif
   OD_TEST_CHECK(strcmp(od_control.od_prog_name, "Acceptance Door") == 0);
   OD_TEST_CHECK(od_control.user_screenwidth == 100);
   OD_TEST_CHECK(od_control.user_screen_length == 30);
   OD_TEST_CHECK(od_control.od_page_len != 0);
   OD_TEST_CHECK(od_control.od_color_char == '\0');
   OD_TEST_CHECK(od_control.od_color_delimiter == '`');
   OD_TEST_CHECK(od_control.od_error == ERR_NONE);
   OD_TEST_CHECK(od_control_get() == &od_control);
   OD_TEST_CHECK(od_get_exit_info() == NULL);
   {
      DWORD seconds;
      BOOL original = od_control.od_silent_mode;
      OD_TEST_CHECK(od_set_door_messages("Time: 10%", "Done"));
      OD_TEST_CHECK(od_set_door_deadline(30, 500, 3));
      OD_TEST_CHECK(od_get_time_budget(&seconds, NULL, NULL) == OD_TIME_DOOR && seconds <= 31);
      OD_TEST_CHECK(od_clear_door_deadline());
      OD_TEST_CHECK(od_set_door_messages(NULL, NULL));
      OD_TEST_CHECK(od_set_door_time_limit(60, 10));
      OD_TEST_CHECK(od_set_door_time_limit(0, 0));
      OD_TEST_CHECK(od_set_silent(!original));
      OD_TEST_CHECK(od_control.od_silent_mode == !original);
      OD_TEST_CHECK(od_set_silent(original));
   }

   od_set_statusline(STATUS_NONE);
   od_set_statusline(STATUS_NORMAL);
#if defined(ODPLAT_DOS) || defined(ODPLAT_DOS32)
   OD_TEST_CHECK(od_control.od_error == ERR_NONE);
#else
   /* Unix and the expanded standalone Windows layout omit status lines. */
   OD_TEST_CHECK(od_control.od_error == ERR_UNSUPPORTED);
#endif
   od_control.od_error = ERR_NONE;
   OD_TEST_CHECK(od_color_config("Bright White on Blue") ==
      (BYTE)(L_WHITE | (D_BLUE << 4)));
   OD_TEST_CHECK(!od_carrier());
   OD_TEST_CHECK(od_control.od_error == ERR_NOREMOTE);
   od_set_dtr(TRUE);

   od_control.od_ker_exec = CountSleepKernel;
   od_sleep(1);
   OD_TEST_CHECK(sleep_kernel_calls == 0);
   od_control.od_ker_exec = NULL;

   od_kernel();

   od_control.user_ansi = TRUE;
   od_control.od_noexit = FALSE;
   od_control.od_ker_exec = KernelExit;
   if(argc == 1)
   {
      OD_TEST_CHECK(!od_get_input(&event, OD_NO_TIMEOUT, GETIN_RAW));
   }
   else if(strcmp(argv[1], "answer") == 0)
   {
      OD_TEST_CHECK(od_get_answer("YN") == '\0');
   }
   else if(strcmp(argv[1], "input") == 0)
   {
      od_input_str(input, 15, 32, 126);
   }
   else if(strcmp(argv[1], "popup") == 0)
   {
      OD_TEST_CHECK(od_popup_menu(NULL, "One|Two", 1, 1, 0, 0) == POPUP_ESCAPE);
   }
   else
   {
      OD_TEST_CHECK(strcmp(argv[1], "chat") == 0);
      od_chat();
      OD_TEST_CHECK(!od_control.od_chat_active);
   }
   OD_TEST_CHECK(kernel_exit_calls == 1);
   OD_TEST_CHECK(before_exit_calls == 1);
   OD_TEST_CHECK(od_get_writeback_info(NULL, NULL, NULL) == ERR_NONE);
   OD_TEST_CHECK(observed != NULL && observed == od_get_exit_info());
   OD_TEST_CHECK(observed->reason == OD_EXIT_EXPLICIT && observed->errorlevel == 23);
   OD_TEST_CHECK(!observed->hangup && observed->ansi && !observed->rip);
   OD_TEST_CHECK(!od_set_door_time_limit(60, 0));
   OD_TEST_CHECK(!od_set_silent(TRUE));
   OD_TEST_CHECK(od_control_get() == NULL);
   OD_TEST_CHECK(od_control.od_error == ERR_GENERALFAILURE);
   od_control.od_error = ERR_NONE;
   OD_TEST_CHECK(!od_reset_inactivity());
   OD_TEST_CHECK(od_control.od_error == ERR_GENERALFAILURE);
   od_control.od_error = ERR_NONE;
   OD_TEST_CHECK(!od_enable_unsolicited_output(TRUE));
   OD_TEST_CHECK(od_control.od_error == ERR_GENERALFAILURE);
   return(0);
}
