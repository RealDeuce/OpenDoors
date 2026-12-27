#include "test_support.h"
#ifdef ODPLAT_NIX
#include <sys/socket.h>
#include <termios.h>
#include <fcntl.h>
#include <unistd.h>
#endif

int main(int argc, char **argv)
{
   tODTerminal *t;
   tODCanvas *canvas;
   tODGlyph glyph = {233,1,14,213,4};
   DWORD painted;
   WORD style = OD_CANVAS_UTF8 | OD_CANVAS_WIDE | OD_CANVAS_INDEXED;
   WORD width, height, caps;
   DWORD key;
   BOOL extended;
   int i, result;
#ifdef ODPLAT_NIX
   struct termios saved = {0}, now = {0};
   int fd, pair[2];
   DWORD remote;
   BOOL both = argc > 1 && !strcmp(argv[1], "both");
   if(argc > 1 && !both)
   {
      OD_TEST_CHECK(!od_terminal_open());
      return 0;
   }
   fd = open("/dev/tty", O_RDWR);
   OD_TEST_CHECK(fd >= 0 && tcgetattr(fd, &saved) == 0);
#else
   DWORD original, current, count, mode;
   HANDLE input, output, active;
   WCHAR shown[2];
   COORD first = {0,0};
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
   canvas = od_canvas_create(81,1);
   OD_TEST_CHECK(canvas != NULL);
   painted = od_screen_generation(FALSE);
   caps = od_canvas_capabilities(canvas,t,style);
   OD_TEST_CHECK(painted == od_screen_generation(FALSE));
#ifdef ODPLAT_WIN32
   OD_TEST_CHECK(caps == (OD_CANVAS_AVAILABLE|OD_CANVAS_BMP_ONLY)
      || caps == (OD_CANVAS_AVAILABLE|style));
#else
   OD_TEST_CHECK(caps == (OD_CANVAS_AVAILABLE|style));
#endif
   OD_TEST_CHECK(od_canvas_put(canvas,0,0,&glyph));
   glyph.scalar=0x2654;
   OD_TEST_CHECK(od_canvas_put(canvas,1,0,&glyph));
   glyph.width=2;
   glyph.scalar=0x4e01;
   OD_TEST_CHECK(od_canvas_put(canvas,79,0,&glyph));
   OD_TEST_CHECK(od_canvas_present(canvas,t,style, 0, 0));
   painted = od_screen_generation(FALSE);
   OD_TEST_CHECK(od_canvas_present(canvas,t,style, 0, 0));
   OD_TEST_CHECK(painted == od_screen_generation(FALSE));
#ifdef ODPLAT_WIN32
   active = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   OD_TEST_CHECK(ReadConsoleOutputCharacterW(active, shown, 2, first, &count));
   fprintf(stderr,"console readback %lu U+%04x U+%04x\n",(unsigned long)count,shown[0],shown[1]);
   OD_TEST_CHECK(count==2 && shown[0]==233 && shown[1]==0x2654);
   OD_TEST_CHECK(od_canvas_present(canvas,t,style,4,2));
   first.X=4; first.Y=2;
   OD_TEST_CHECK(ReadConsoleOutputCharacterW(active, shown, 2, first, &count));
   OD_TEST_CHECK(count==2 && shown[0]==233 && shown[1]==0x2654);
   if(caps & OD_CANVAS_BMP_ONLY)
   {
      WORD attr;
      OD_TEST_CHECK(ReadConsoleOutputAttribute(active, &attr, 1, first, &count));
      OD_TEST_CHECK(count == 1 && attr == 14);
   }
   CloseHandle(active);
#endif
   glyph.width=1;
   glyph.scalar='Z';
   OD_TEST_CHECK(od_canvas_put(canvas,1,0,&glyph));
   OD_TEST_CHECK(od_canvas_present(canvas,t,style, 0, 0));
   OD_TEST_CHECK(painted != od_screen_generation(FALSE));
#ifdef ODPLAT_NIX
   for(i = 0; i < 6; ++i)
#else
   for(i = 0; i < 2; ++i)
#endif
   {
      do {
         result = od_terminal_poll(t, &key, &extended);
      } while(result == 0);
      OD_TEST_CHECK(result == 1);
      if(!i) OD_TEST_CHECK(extended && key == OD_KEY_UP);
      else if(i == 1) OD_TEST_CHECK(!extended && key == 233);
#ifdef ODPLAT_NIX
      else if(i == 2) OD_TEST_CHECK(extended && key == OD_KEY_END);
      else if(i == 4 || (i == 3 && saved.c_cc[VERASE] == 127))
         OD_TEST_CHECK(!extended && key == 8);
      else OD_TEST_CHECK(extended && key == OD_KEY_DELETE);
#endif
   }
   OD_TEST_CHECK(od_terminal_close(t));
   t = od_terminal_open();
   OD_TEST_CHECK(t && od_canvas_present(canvas,t,style, 0, 0));
   OD_TEST_CHECK(od_terminal_close(t));

#ifdef ODPLAT_NIX
   OD_TEST_CHECK(tcgetattr(fd, &now) == 0);
#if defined(__APPLE__) && defined(PENDIN)
   /* Darwin marks pending input for reprocessing on returning to canonical
    * mode. PENDIN reports kernel state, independent of the saved settings. */
   now.c_lflag &= ~PENDIN;
   saved.c_lflag &= ~PENDIN;
#endif
   if(now.c_lflag != saved.c_lflag)
      fprintf(stderr, "local flags changed from %lx to %lx\n",
         (unsigned long)saved.c_lflag, (unsigned long)now.c_lflag);
   OD_TEST_CHECK(now.c_lflag == saved.c_lflag);
   OD_TEST_CHECK(now.c_iflag == saved.c_iflag);
   OD_TEST_CHECK(now.c_cflag == saved.c_cflag);
   OD_TEST_CHECK(now.c_oflag == saved.c_oflag);
   OD_TEST_CHECK(!memcmp(now.c_cc, saved.c_cc, sizeof(now.c_cc)));
   OD_TEST_CHECK(cfgetispeed(&now) == cfgetispeed(&saved));
   OD_TEST_CHECK(cfgetospeed(&now) == cfgetospeed(&saved));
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
   if(both)
   {
      fd = open("/dev/tty", O_RDWR);
      OD_TEST_CHECK(fd >= 0 && dup2(fd, STDOUT_FILENO) == STDOUT_FILENO);
      close(fd);
      OD_TEST_CHECK(isatty(STDOUT_FILENO));
      OD_TEST_CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
      od_control.od_force_local = FALSE;
      od_control.od_silent_mode = FALSE;
      od_control.od_use_socket = TRUE;
      od_control.od_open_handle = (DWORD_PTR)pair[0];
      od_control.baud = 38400;
      od_control.user_ansi = TRUE;
   }
#endif
   od_init();
   OD_TEST_CHECK(!od_terminal_open());
#ifdef ODPLAT_NIX
   if(both)
   {
      char wire[2048];
      ssize_t n;
      OD_TEST_CHECK(od_canvas_present(canvas,NULL,style | OD_CANVAS_REMOTE, 0, 0));
      remote = od_screen_generation(TRUE);
      OD_TEST_CHECK(od_canvas_present(canvas,NULL,0, 0, 0));
      painted = od_screen_generation(FALSE);
      OD_TEST_CHECK(od_canvas_present(canvas,NULL,0, 0, 0));
      OD_TEST_CHECK(painted == od_screen_generation(FALSE));
      od_canvas_invalidate(canvas,FALSE);
      OD_TEST_CHECK(od_canvas_present(canvas,NULL,0, 0, 0));
      OD_TEST_CHECK(painted != od_screen_generation(FALSE));
      OD_TEST_CHECK(od_canvas_present(canvas,NULL,style | OD_CANVAS_REMOTE, 0, 0));
      OD_TEST_CHECK(remote == od_screen_generation(TRUE));
      n = recv(pair[1],wire,sizeof(wire)-1,MSG_DONTWAIT);
      OD_TEST_CHECK(n > 0);
      wire[n] = '\0';
      OD_TEST_CHECK(strstr(wire,"\303\251Z") != NULL);
      OD_TEST_CHECK(getchar() == 'Y');
      close(pair[1]);
   }
#endif
   od_canvas_free(canvas);
   od_exit(0,FALSE);
   OD_TEST_CHECK(od_get_exit_info() != NULL);
   return 0;
}
