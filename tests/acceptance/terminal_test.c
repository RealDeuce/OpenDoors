#include "test_support.h"
#ifdef ODPLAT_NIX
#include <termios.h>
#include <fcntl.h>
#include <unistd.h>
#endif

int main(int argc, char **argv)
{
   tODTerminal *t;
   WORD width, height;
   DWORD key;
   BOOL extended;
   int i, result;
#ifdef ODPLAT_NIX
   struct termios saved, now;
   int fd;
   if(argc > 1)
   {
      OD_TEST_CHECK(!od_terminal_open());
      return 0;
   }
   fd = open("/dev/tty", O_RDWR);
   OD_TEST_CHECK(fd >= 0 && tcgetattr(fd, &saved) == 0);
#else
   DWORD original, current, count, mode;
   HANDLE input, output;
   INPUT_RECORD records[2];
   CONSOLE_CURSOR_INFO before, after;
   FreeConsole();
   OD_TEST_CHECK(!od_terminal_open());
   OD_TEST_CHECK(AllocConsole());
   input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   output = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   OD_TEST_CHECK(GetConsoleMode(input, &original));
   OD_TEST_CHECK(GetConsoleMode(output, &mode));
   OD_TEST_CHECK(GetConsoleCursorInfo(output, &before));
#endif
   (void)argc; (void)argv;
   ODTestConfigureLocal();
   t = od_terminal_open();
   OD_TEST_CHECK(t && !od_terminal_open());
   od_init();
   OD_TEST_CHECK(od_control.od_error == ERR_GENERALFAILURE);
   OD_TEST_CHECK(od_terminal_size(t, &width, &height));
#ifdef ODPLAT_NIX
   OD_TEST_CHECK(width == 80 && height == 24);
   OD_TEST_CHECK(tcgetattr(fd, &now) == 0 && !(now.c_lflag & ICANON));
#else
   OD_TEST_CHECK(width && height);
   memset(records, 0, sizeof(records));
   for(i=0;i<2;++i)
   {
      records[i].EventType = KEY_EVENT;
      records[i].Event.KeyEvent.bKeyDown = TRUE;
      records[i].Event.KeyEvent.wRepeatCount = 1;
   }
   records[0].Event.KeyEvent.wVirtualKeyCode = VK_UP;
   records[0].Event.KeyEvent.wVirtualScanCode = OD_KEY_UP;
   records[1].Event.KeyEvent.uChar.UnicodeChar = 233;
   OD_TEST_CHECK(WriteConsoleInputW(input, records, 2, &count) && count == 2);
#endif
   for(i = 0; i < 2; ++i)
   {
      do {
         result = od_terminal_poll(t, &key, &extended);
      } while(result == 0);
      OD_TEST_CHECK(result == 1);
      if(!i) OD_TEST_CHECK(extended && key == OD_KEY_UP);
      else OD_TEST_CHECK(!extended && key == 233);
   }
   OD_TEST_CHECK(od_terminal_close(t));
   t = od_terminal_open();
   OD_TEST_CHECK(t && od_terminal_close(t));
#ifdef ODPLAT_NIX
   OD_TEST_CHECK(tcgetattr(fd, &now) == 0);
   OD_TEST_CHECK(now.c_lflag == saved.c_lflag && now.c_iflag == saved.c_iflag &&
      now.c_cflag == saved.c_cflag && now.c_oflag == saved.c_oflag &&
      !memcmp(now.c_cc, saved.c_cc, sizeof(now.c_cc)) &&
      cfgetispeed(&now) == cfgetispeed(&saved) && cfgetospeed(&now) == cfgetospeed(&saved));
   close(fd);
   OD_TEST_CHECK(getchar() == 'X');
#else
   OD_TEST_CHECK(GetConsoleMode(input, &current) && current == original);
   OD_TEST_CHECK(GetConsoleMode(output, &current) && current == mode);
   OD_TEST_CHECK(GetConsoleCursorInfo(output, &after));
   OD_TEST_CHECK(before.bVisible == after.bVisible && before.dwSize == after.dwSize);
   CloseHandle(input);
   CloseHandle(output);
#endif
   OD_TEST_CHECK(!od_get_exit_info());
   od_control.od_error = 0;
   od_control.od_info_type = CUSTOM;
#ifdef ODPLAT_NIX
   od_control.baud = 1;
#endif
   od_init();
   OD_TEST_CHECK(!od_terminal_open());
   od_exit(0,FALSE);
   OD_TEST_CHECK(od_get_exit_info() != NULL);
   return 0;
}
