/* Common st_console presenter for in-process and helper displays. */

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define BUILDING_OPENDOORS

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "OpenDoor.h"
#include "ODUnixDisplay.h"
#include "ODDisplayConsole.h"
#include "st_console.h"
#include "st_codepage.h"
#include "cp437.h"

typedef struct {
   int fd;
   size_t offset;
   size_t length;
   /* Room for one 80x25 ANSI update, including styles and positioning. */
   unsigned char bytes[128 * OD_UNIX_DISPLAY_WIDTH * OD_UNIX_DISPLAY_HEIGHT];
   bool pending;
   unsigned char cells[OD_UNIX_DISPLAY_BYTES];
   unsigned column;
   unsigned row;
   int visible;
} tODTerminalOutput;

struct ODDisplayConsole {
   st_console_t *console;
   tODTerminalOutput *terminal;
};

static int terminal_write(void *context, const void *data, size_t size)
{
   tODTerminalOutput *terminal = context;

   if(size > sizeof(terminal->bytes) - terminal->length)
      return(ENOBUFS);
   memcpy(terminal->bytes + terminal->length, data, size);
   terminal->length += size;
   return(0);
}

/* One nonblocking write per attempt. Keep any partial escape sequence in
 * order with the rest of the update. Positive means there are bytes left. */
static int terminal_flush(tODTerminalOutput *terminal)
{
   ssize_t written;

   if(terminal->length == 0)
      return(0);
   written = write(terminal->fd, terminal->bytes + terminal->offset,
      terminal->length - terminal->offset);
   if(written < 0)
      return(errno == EAGAIN || errno == EINTR ? 1 : -1);
   terminal->offset += (size_t)written;
   if(terminal->offset != terminal->length)
      return(1);
   terminal->offset = terminal->length = 0;
   return(0);
}

tODDisplayConsole *ODDisplayConsoleOpen(tODDisplayBackend backend, int interactive)
{
   static const struct st_console_font font = {
      .bitmap = font_0_8x16,
      .bitmap_size = sizeof(font_0_8x16),
      .width = 8,
      .height = 16,
      .glyph_count = 256,
      .row_stride = 1,
      .glyph_stride = 16,
      .mapping = codepage_0_mapping,
      .mapping_count = sizeof(codepage_0_mapping) / sizeof(codepage_0_mapping[0]),
      .fallback_glyph = '?'
   };
   struct st_console_ansi_io ansi = {.write = terminal_write};
   const struct st_console_config config = {
      .columns = OD_UNIX_DISPLAY_WIDTH,
      .rows = OD_UNIX_DISPLAY_HEIGHT,
      .cell_width = 8,
      .cell_height = 16
   };
   struct st_console_display_config display = {0};
   static const enum st_console_backend backends[] = {
      ST_CONSOLE_BACKEND_ANSI, ST_CONSOLE_BACKEND_WAYLAND, ST_CONSOLE_BACKEND_X11,
      ST_CONSOLE_BACKEND_QUARTZ, ST_CONSOLE_BACKEND_SDL
   };
   tODDisplayConsole *display_console;
   uint16_t font_id;

   if(backend == kODDisplayWayland)
   {
      const char *name = getenv("WAYLAND_DISPLAY");
      const char *runtime = getenv("XDG_RUNTIME_DIR");
      bool absolute_path = name != NULL && name[0] == '/';
      bool runtime_dir = runtime != NULL && runtime[0] != '\0';

      /* libwayland reports a missing runtime directory on stderr. */
      if(!absolute_path && !runtime_dir && getenv("WAYLAND_SOCKET") == NULL)
         return(NULL);
   }
   display.backend = backends[backend];
   display_console = calloc(1, sizeof(*display_console));
   if(display_console == NULL)
      return(NULL);
   if(backend == kODDisplayTTY && !interactive)
   {
      char path[PATH_MAX];
      tODTerminalOutput *terminal;

      /* Open a separate file description so stdout and inherited copies
       * keep their original blocking behavior. */
      if(ttyname_r(STDOUT_FILENO, path, sizeof(path)) != 0)
         goto failed;
      terminal = calloc(1, sizeof(*terminal));
      if(terminal == NULL)
         goto failed;
      display_console->terminal = terminal;
      terminal->fd = open(path, O_WRONLY | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
      if(terminal->fd == -1)
         goto failed;
      ansi.context = terminal;
      display.ansi_io = &ansi;
   }
   if(st_console_create(&display_console->console, &display, &config) != 0)
      goto failed;
   if(st_console_register_static_font(display_console->console, &font, &font_id) != 0
      || font_id != 0)
   {
      st_console_destroy(display_console->console);
      goto failed;
   }
   if(backend != kODDisplayTTY)
      (void)st_console_set_title(display_console->console, "OpenDoors");
   return(display_console);

failed:
   if(display_console->terminal != NULL)
   {
      if(display_console->terminal->fd != -1)
         close(display_console->terminal->fd);
      free(display_console->terminal);
   }
   free(display_console);
   return(NULL);
}

int ODDisplayConsoleRender(tODDisplayConsole *display_console, const unsigned char *screen,
   unsigned column, unsigned row, int visible)
{
   static const unsigned int colours[] =
      {0, 4, 2, 6, 1, 5, 3, 7, 8, 12, 10, 14, 9, 13, 11, 15};
   struct st_console_rect rectangle = {0, 0};
   struct st_console_cell cells[OD_UNIX_DISPLAY_WIDTH * OD_UNIX_DISPLAY_HEIGHT];
   bool cursor_visible;
   size_t index;
   int result;
   uint32_t columns;
   uint32_t rows;
   st_console_t *console = display_console->console;
   tODTerminalOutput *terminal = display_console->terminal;

   if(terminal != NULL)
   {
      result = terminal_flush(terminal);
      if(result < 0)
         return(1);
      if(result > 0)
      {
         /* Keep the newest screen while the previous ANSI update drains.
          * The renderer computes its next diff against the drained update. */
         if(screen != NULL)
         {
            memcpy(terminal->cells, screen, sizeof(terminal->cells));
            terminal->column = column;
            terminal->row = row;
            terminal->visible = visible;
            terminal->pending = true;
         }
         return(0);
      }
      if(screen == NULL)
      {
         if(!terminal->pending)
            return(0);
         screen = terminal->cells;
         column = terminal->column;
         row = terminal->row;
         visible = terminal->visible;
      }
      terminal->pending = false;
   }
   if(st_console_size(console, &columns, &rows) != 0)
      return(1);
   rectangle.width = columns < OD_UNIX_DISPLAY_WIDTH ? columns : OD_UNIX_DISPLAY_WIDTH;
   rectangle.height = rows < OD_UNIX_DISPLAY_HEIGHT ? rows : OD_UNIX_DISPLAY_HEIGHT;
   cursor_visible = visible && column < rectangle.width && row < rectangle.height;

   for(index = 0; index < sizeof(cells) / sizeof(cells[0]); ++index)
   {
      const unsigned char *source = screen + index * 2;
      cells[index] = (struct st_console_cell){
         .glyph = source[0] != 0 ? source[0] : ' ',
         .foreground = colours[source[1] & 15u],
         .background = colours[(source[1] >> 4) & 7u],
         .flags = (source[1] & 0x80) ? ST_CONSOLE_CELL_BLINK : 0
      };
   }

   if(st_console_begin_update(console) != 0)
      return(1);
   result = st_console_write_complete_cells(console, &rectangle, cells,
      OD_UNIX_DISPLAY_WIDTH);
   if(result == 0 && cursor_visible)
      result = st_console_set_position(console, column, row);
   if(result == 0)
      result = st_console_set_cursor(console, cursor_visible,
         ST_CONSOLE_CURSOR_UNDERLINE);
   if(st_console_end_update(console) != 0 || result != 0)
      return(1);
   if(st_console_present(console) != 0)
      return(1);
   return(terminal != NULL && terminal_flush(terminal) < 0);
}

static uint16_t ODDisplayConsoleKey(const struct st_console_event *event)
{
   static const uint8_t extended[] = {
      OD_KEY_UP, OD_KEY_DOWN, OD_KEY_LEFT, OD_KEY_RIGHT, OD_KEY_INSERT,
      OD_KEY_DELETE, OD_KEY_HOME, OD_KEY_END, OD_KEY_PGUP, OD_KEY_PGDN,
      OD_KEY_F1, OD_KEY_F2, OD_KEY_F3, OD_KEY_F4, OD_KEY_F5, OD_KEY_F6,
      OD_KEY_F7, OD_KEY_F8, OD_KEY_F9, OD_KEY_F10, OD_KEY_F11, OD_KEY_F12
   };
   uint16_t key = 0;
   uint8_t character;

   switch(event->type)
   {
      case ST_CONSOLE_EVENT_KEY_CODE:
         if(event->data.key.code == '\t' && (event->data.key.modifiers & ST_CONSOLE_MODIFIER_SHIFT))
            key = OD_KEY_SHIFTTAB << 8;
         else if(event->data.key.code < 128)
            key = event->data.key.code;
         else if(event->data.key.code >= ST_CONSOLE_KEY_UP
            && event->data.key.code <= ST_CONSOLE_KEY_F12)
            key = (uint16_t)extended[event->data.key.code - ST_CONSOLE_KEY_UP] << 8;
         break;
      case ST_CONSOLE_EVENT_TEXT:
         if(st_codepage_from_unicode(&character, ST_CODEPAGE_CP437, event->data.text.codepoint))
            key = character;
         break;
      case ST_CONSOLE_EVENT_DOORWAY_KEY:
         key = (uint16_t)event->data.doorway_key.scan_code << 8;
         break;
      case ST_CONSOLE_EVENT_CODEPAGE_BYTE:
         key = event->data.codepage_byte;
         break;
      default:
         break;
   }
   return(key);
}

int ODDisplayConsoleReadKey(tODDisplayConsole *console, unsigned short *key)
{
   struct st_console_event event;

   while(st_console_event_try(console->console, &event) == 0)
   {
      if(event.type == ST_CONSOLE_EVENT_CLOSE)
         return(-1);
      *key = ODDisplayConsoleKey(&event);
      if(*key != 0)
         return(1);
   }
   return(0);
}

void ODDisplayConsoleClose(tODDisplayConsole *console, int output_only_terminal)
{
   tODTerminalOutput *terminal = console->terminal;

   if(terminal != NULL)
   {
      /* Discard queued display output. Cancel an escape sequence that was
       * partially written so the terminal can interpret the reset. */
      terminal->length = terminal->offset != 0 ? 1 : 0;
      terminal->bytes[0] = '\030';
      terminal->offset = 0;
   }
   st_console_destroy(console->console);
   if(terminal != NULL)
   {
      if(output_only_terminal)
         (void)terminal_write(terminal, "\r\n", 2);
      (void)terminal_flush(terminal);
      close(terminal->fd);
      free(terminal);
   }
   free(console);
}
