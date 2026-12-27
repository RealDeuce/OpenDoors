/* Exclusive, pre-session console services. Never redirect the caller's
 * standard streams or borrow a handle owned by the launching BBS. */
#define BUILDING_OPENDOORS
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "OpenDoor.h"
#include "ODCore.h"
#include "ODCP437.h"

#ifdef ODPLAT_NIX
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <termios.h>
#endif

#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
struct ODTerminal {
   BOOL active, restore;
#ifdef ODPLAT_NIX
   int fd;
   struct termios saved;
   BYTE bytes[64];
   unsigned count;
   tODInputDeadline stamp;
#else
   HANDLE in, out, saved;
   DWORD mode;
   BOOL switched;
   DWORD high, key;
   WORD repeats;
   BOOL extended;
#endif
};
static tODTerminal editor;

/* A door keeps its claim for the remainder of the process. */
BOOL ODTerminalClaim(BOOL acquire)
{
#ifdef ODPLAT_NIX
   static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
   static BOOL owned;
   BOOL was;
   pthread_mutex_lock(&mutex);
   was = owned;
   owned = acquire;
   pthread_mutex_unlock(&mutex);
   return !was;
#else
   static volatile LONG owned;
   return !InterlockedExchange(&owned, acquire);
#endif
}
#endif

#ifdef ODPLAT_NIX
static BOOL ODTerminalWrite(tODTerminal *t, const char *data, INT length)
{
   ssize_t n;
   while(length)
   {
      n = write(t->fd, data, length);
      if(n < 0 && errno == EINTR) continue;
      if(n <= 0) return FALSE;
      data += n;
      length -= (INT)n;
   }
   return TRUE;
}
#endif

ODAPIDEF tODTerminal * ODCALL od_terminal_open(void)
{
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   tODTerminal *t = &editor;
#ifdef ODPLAT_NIX
   struct termios raw;
#endif
   if(!ODTerminalClaim(TRUE)) return NULL;
   memset(t, 0, sizeof(*t));
   t->active = TRUE;
#ifdef ODPLAT_NIX
   t->fd = open("/dev/tty", O_RDWR | O_NOCTTY | O_CLOEXEC);
   if(t->fd < 0) goto fail;
   if(tcgetattr(t->fd, &t->saved) != 0) goto fail;
   raw = t->saved;
   raw.c_iflag = raw.c_oflag = raw.c_lflag = 0;
   raw.c_cflag &= ~(CSIZE | PARENB);
   raw.c_cflag |= CS8;
   raw.c_cc[VMIN] = raw.c_cc[VTIME] = 0;
   if(tcsetattr(t->fd, TCSANOW, &raw) != 0) goto fail;
   t->restore = TRUE;
   if(!ODTerminalWrite(t, "\033[?1049h", 8)) goto fail;
#else
   t->saved = t->out = INVALID_HANDLE_VALUE;
   t->in = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   if(t->in == INVALID_HANDLE_VALUE) goto fail;
   t->saved = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   if(t->saved == INVALID_HANDLE_VALUE) goto fail;
   t->out = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CONSOLE_TEXTMODE_BUFFER, NULL);
   if(t->out == INVALID_HANDLE_VALUE) goto fail;
   if(!GetConsoleMode(t->in, &t->mode)) goto fail;
   if(!SetConsoleMode(t->in, ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS)) goto fail;
   t->restore = TRUE;
   if(!SetConsoleActiveScreenBuffer(t->out)) goto fail;
   t->switched = TRUE;
#endif
   ++dwODLocalGeneration;
   return t;
fail:
   od_terminal_close(t);
#endif
   return NULL;
}

ODAPIDEF BOOL ODCALL od_terminal_close(tODTerminal *t)
{
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   BOOL ok = TRUE;
   if(t != &editor || !t->active) return FALSE;
#ifdef ODPLAT_NIX
   if(t->restore)
   {
      if(!ODTerminalWrite(t, "\033[?1049l", 8)) ok = FALSE;
      if(tcsetattr(t->fd, TCSANOW, &t->saved) != 0) ok = FALSE;
   }
   if(t->fd >= 0 && close(t->fd) != 0) ok = FALSE;
#else
   if(t->switched && !SetConsoleActiveScreenBuffer(t->saved)) ok = FALSE;
   if(t->restore && !SetConsoleMode(t->in, t->mode)) ok = FALSE;
   if(t->out != INVALID_HANDLE_VALUE && !CloseHandle(t->out)) ok = FALSE;
   if(t->saved != INVALID_HANDLE_VALUE && !CloseHandle(t->saved)) ok = FALSE;
   if(t->in != INVALID_HANDLE_VALUE && !CloseHandle(t->in)) ok = FALSE;
#endif
   t->active = FALSE;
   ++dwODLocalGeneration;
   ODTerminalClaim(FALSE);
   return ok;
#else
   (void)t;
   return FALSE;
#endif
}

ODAPIDEF BOOL ODCALL od_terminal_size(tODTerminal *t, WORD *columns, WORD *rows)
{
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#ifdef ODPLAT_NIX
   struct winsize size;
#else
   CONSOLE_SCREEN_BUFFER_INFO size;
#endif
   if(t != &editor || !t->active || !columns || !rows) return FALSE;
#ifdef ODPLAT_NIX
   if(ioctl(t->fd, TIOCGWINSZ, &size) != 0) return FALSE;
   *columns = size.ws_col;
   *rows = size.ws_row;
#else
   if(!GetConsoleScreenBufferInfo(t->out, &size)) return FALSE;
   *columns = size.srWindow.Right - size.srWindow.Left + 1;
   *rows = size.srWindow.Bottom - size.srWindow.Top + 1;
#endif
   return TRUE;
#else
   (void)t; (void)columns; (void)rows;
   return FALSE;
#endif
}

ODAPIDEF INT ODCALL od_terminal_poll(tODTerminal *t, DWORD *key, BOOL *extended)
{
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#ifdef ODPLAT_NIX
   int used = 0;
   ssize_t n;
#else
   DWORD count, ch;
   INPUT_RECORD record;
   KEY_EVENT_RECORD *press = &record.Event.KeyEvent;
#endif
   if(t != &editor || !t->active || !key || !extended) return -1;
#ifdef ODPLAT_NIX
   if(t->count)
      used = ODTerminalKey(t->bytes, t->count, &t->stamp, key, extended);
   if(!used)
   {
      if(t->count >= sizeof(t->bytes)) return -1;
      /* VMIN and VTIME are both zero, so an incomplete key never waits. */
      n = read(t->fd, t->bytes + t->count, sizeof(t->bytes) - t->count);
      if(n < 0) return errno == EINTR ? 0 : -1;
      if(!n) return 0;
      t->count += (unsigned)n;
      ODSessionTimeGet(&t->stamp.dwSeconds, &t->stamp.wMilliseconds);
      used = ODTerminalKey(t->bytes, t->count, &t->stamp, key, extended);
      if(!used) return 0;
   }
   /* A Unix tty can assign DEL to erase. Only reinterpret the single
    * byte here, never a forward Delete escape sequence or a BBS key. */
   if(t->bytes[0] == 127 && t->saved.c_cc[VERASE] == 127)
   {
      *key = '\b';
      *extended = FALSE;
   }
   t->count -= used;
   memmove(t->bytes, t->bytes + used, t->count);
#else
   if(!t->repeats)
   {
      if(!GetNumberOfConsoleInputEvents(t->in, &count)) return -1;
      if(!count) return 0;
      if(!ReadConsoleInputW(t->in, &record, 1, &count)) return -1;
      if(record.EventType != KEY_EVENT || !press->bKeyDown) return 0;
      ch = press->uChar.UnicodeChar;
      t->extended = ch == 0;
      if(!ch)
      {
         if(press->wVirtualKeyCode >= VK_SHIFT && press->wVirtualKeyCode <= VK_MENU)
            return 0;
         ch = press->wVirtualScanCode;
      }
      else if(ch >= 0xd800 && ch < 0xe000)
      {
         if(ch < 0xdc00)
         {
            t->high = ch;
            return 0;
         }
         ch = t->high ? 0x10000 + ((t->high - 0xd800) << 10) + ch - 0xdc00 : 0xfffd;
      }
      t->high = 0;
      t->key = ch;
      t->repeats = press->wRepeatCount;
   }
   --t->repeats;
   *key = t->key;
   *extended = t->extended;
#endif
   return 1;
#else
   (void)t; (void)key; (void)extended;
   return -1;
#endif
}

#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
/* Canvas packets end on complete characters and are at most 512 bytes.
 * A null editor denotes the active session's local console. */
BOOL ODTerminalOutput(tODTerminal *t, const char *data, INT length, BOOL utf8)
{
#ifdef ODPLAT_NIX
   tODTerminal local;
   (void)utf8;
   if(!t)
   {
      if(fflush(stdout) != 0) return FALSE;
      local.fd = STDOUT_FILENO;
      t = &local;
   }
   return ODTerminalWrite(t, data, length);
#else
   WCHAR buffer[512];
   DWORD mode, n, pos = 0;
   int count;
   BOOL ok = FALSE;
   HANDLE h = t ? t->out : CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   if(h == INVALID_HANDLE_VALUE) return FALSE;
   if(!GetConsoleMode(h, &mode)) goto done;
   /* 0x0004 is ENABLE_VIRTUAL_TERMINAL_PROCESSING on newer SDKs. */
   if(!SetConsoleMode(h, mode | ENABLE_PROCESSED_OUTPUT | 4)) goto done;
   count = MultiByteToWideChar(utf8 ? CP_UTF8 : 437, 0, data, length, buffer, 512);
   if(count)
   {
      while(pos < (DWORD)count)
      {
         if(!WriteConsoleW(h, buffer + pos, count - pos, &n, NULL) || !n) break;
         pos += n;
      }
      ok = pos == (DWORD)count;
   }
   if(!SetConsoleMode(h, mode)) ok = FALSE;
done:
   if(!t && !CloseHandle(h)) ok = FALSE;
   return ok;
#endif
}
#endif
