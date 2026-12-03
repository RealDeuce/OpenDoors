/* Common st_console presenter for in-process and helper displays. */

#define BUILDING_OPENDOORS

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "OpenDoor.h"
#include "ODUnixDisplay.h"
#include "ODDisplayConsole.h"
#include "st_console.h"
#include "st_codepage.h"
#include "cp437.h"

static int terminal_write(void *context, const void *data, size_t size)
{
   FILE *stream = context;

   if(fwrite(data, 1, size, stream) != size || fflush(stream) != 0)
      return(EIO);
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
   const struct st_console_ansi_io ansi = {.write = terminal_write, .context = stdout};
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
   st_console_t *console;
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
   if(backend == kODDisplayTTY && !interactive)
      display.ansi_io = &ansi;
   if(st_console_create(&console, &display, &config) != 0)
      return(NULL);
   if(st_console_register_static_font(console, &font, &font_id) != 0 || font_id != 0)
   {
      st_console_destroy(console);
      return(NULL);
   }
   if(backend != kODDisplayTTY)
      (void)st_console_set_title(console, "OpenDoors");
   return(console);
}

int ODDisplayConsoleRender(tODDisplayConsole *console, const unsigned char *screen,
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
   return(st_console_present(console) != 0);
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

   while(st_console_event_try(console, &event) == 0)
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
   static const char reset[] = "\033[0m\033[?25h\r\n";

   st_console_destroy(console);
   if(output_only_terminal)
      (void)terminal_write(stdout, reset, sizeof(reset) - 1);
}
