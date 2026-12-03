/* SyncTERM console presenter for the OpenDoors operator screen. */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "OpenDoor.h"
#include "ODUnixDisplay.h"
#include "st_console.h"
#include "st_codepage.h"
#include "cp437.h"

#ifdef OD_DISPLAY_QUARTZ
int st_console_quartz_run_application(int argc, char **argv,
   int (*application_main)(int, char **));
#endif

static int terminal_write(void *context, const void *data, size_t size)
{
   FILE *stream = context;

   if(fwrite(data, 1, size, stream) != size || fflush(stream) != 0)
      return(EIO);
   return(0);
}

static int render(st_console_t *console, const tODUnixDisplayFrame *frame)
{
   static const unsigned int colours[] =
      {0, 4, 2, 6, 1, 5, 3, 7, 8, 12, 10, 14, 9, 13, 11, 15};
   struct st_console_rect rectangle = {0, 0};
   uint32_t columns;
   uint32_t rows;
   if(st_console_size(console, &columns, &rows) != 0)
      return(1);
   rectangle.width = columns < OD_UNIX_DISPLAY_WIDTH ? columns : OD_UNIX_DISPLAY_WIDTH;
   rectangle.height = rows < OD_UNIX_DISPLAY_HEIGHT ? rows : OD_UNIX_DISPLAY_HEIGHT;
   bool cursor_visible = frame->visible && frame->column < rectangle.width
      && frame->row < rectangle.height;
   struct st_console_cell cells[OD_UNIX_DISPLAY_WIDTH * OD_UNIX_DISPLAY_HEIGHT];
   size_t index;

   for(index = 0; index < sizeof(cells) / sizeof(cells[0]); ++index)
   {
      const unsigned char *source = frame->cells + index * 2;
      cells[index] = (struct st_console_cell){
         .glyph = source[0] != 0 ? source[0] : ' ',
         .foreground = colours[source[1] & 15u],
         .background = colours[source[1] >> 4]
      };
   }

   if(st_console_begin_update(console) != 0)
      return(1);
   int result = st_console_write_complete_cells(console, &rectangle, cells,
      OD_UNIX_DISPLAY_WIDTH);
   if(result == 0 && cursor_visible)
      result = st_console_set_position(console, frame->column, frame->row);
   if(result == 0)
      result = st_console_set_cursor(console, cursor_visible,
         ST_CONSOLE_CURSOR_UNDERLINE);
   if(st_console_end_update(console) != 0 || result != 0)
      return(1);
   return(st_console_present(console) != 0);
}

static void queue_key(tODUnixDisplayShared *mapping, const struct st_console_event *event)
{
   static const uint8_t extended[] = {
      OD_KEY_UP, OD_KEY_DOWN, OD_KEY_LEFT, OD_KEY_RIGHT, OD_KEY_INSERT,
      OD_KEY_DELETE, OD_KEY_HOME, OD_KEY_END, OD_KEY_PGUP, OD_KEY_PGDN,
      OD_KEY_F1, OD_KEY_F2, OD_KEY_F3, OD_KEY_F4, OD_KEY_F5, OD_KEY_F6,
      OD_KEY_F7, OD_KEY_F8, OD_KEY_F9, OD_KEY_F10, OD_KEY_F11, OD_KEY_F12
   };
   uint16_t key = 0;
   uint8_t character;
   unsigned write;
   unsigned next;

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
   if(key == 0)
      return;
   write = atomic_load_explicit(&mapping->key_write, memory_order_relaxed);
   next = (write + 1) % OD_UNIX_DISPLAY_KEY_COUNT;
   if(next != atomic_load_explicit(&mapping->key_read, memory_order_acquire))
   {
      mapping->keys[write] = key;
      atomic_store_explicit(&mapping->key_write, next, memory_order_release);
   }
}

static int display_main(int argc, char **argv)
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
   enum st_console_backend backends[2];
   unsigned num_backends = 1;
   unsigned index;
   unsigned read_slot = 1;
   struct pollfd lifetime = {.fd = OD_UNIX_DISPLAY_PIPE_FD, .events = POLLIN};
   tODUnixDisplayShared *mapping;
   st_console_t *console = NULL;
   struct st_console_event event;
   uint16_t font_id;
   struct stat state;
   int result = 0;
   bool interactive = argc == 3;

   if(strcmp(argv[1], "tty") == 0)
   {
      if(!isatty(STDOUT_FILENO))
         return(1);
      backends[0] = ST_CONSOLE_BACKEND_ANSI;
      if(!interactive)
         display.ansi_io = &ansi;
   }
   else if(strcmp(argv[1], "wayland") == 0)
      backends[0] = ST_CONSOLE_BACKEND_WAYLAND;
   else if(strcmp(argv[1], "x11") == 0)
      backends[0] = ST_CONSOLE_BACKEND_X11;
   else if(strcmp(argv[1], "quartz") == 0)
      backends[0] = ST_CONSOLE_BACKEND_QUARTZ;
   else
   {
#ifdef OD_DISPLAY_QUARTZ
      backends[0] = ST_CONSOLE_BACKEND_QUARTZ;
#else
      backends[0] = ST_CONSOLE_BACKEND_WAYLAND;
      backends[1] = ST_CONSOLE_BACKEND_X11;
      num_backends = 2;
#endif
   }

   if(fstat(OD_UNIX_DISPLAY_MEMORY_FD, &state) != 0
      || state.st_size != (off_t)sizeof(*mapping))
      return(1);
   mapping = mmap(NULL, sizeof(*mapping), PROT_READ | PROT_WRITE, MAP_SHARED,
      OD_UNIX_DISPLAY_MEMORY_FD, 0);
   close(OD_UNIX_DISPLAY_MEMORY_FD);
   if(mapping == MAP_FAILED)
      return(1);

   for(index = 0; index < num_backends; ++index)
   {
      display.backend = backends[index];
      if(st_console_create(&console, &display, &config) == 0)
         break;
   }
   if(index == num_backends)
   {
      munmap(mapping, sizeof(*mapping));
      return(1);
   }

   if(st_console_register_static_font(console, &font, &font_id) != 0
      || font_id != 0)
      result = 1;
   else
   {
      if(display.backend != ST_CONSOLE_BACKEND_ANSI)
         (void)st_console_set_title(console, "OpenDoors");
      if(interactive)
         atomic_store_explicit(&mapping->interactive, 1, memory_order_release);
   }
   while(result == 0)
   {
      while(st_console_event_try(console, &event) == 0)
      {
         if(event.type == ST_CONSOLE_EVENT_CLOSE)
            goto finished;
         if(interactive)
            queue_key(mapping, &event);
      }
      if(atomic_load_explicit(&mapping->pending, memory_order_acquire)
         & OD_UNIX_DISPLAY_READY)
      {
         read_slot = atomic_exchange_explicit(&mapping->pending, read_slot,
            memory_order_acq_rel) & OD_UNIX_DISPLAY_SLOT;
         if(read_slot >= 3 || render(console, &mapping->frames[read_slot]) != 0)
         {
            result = 1;
            break;
         }
      }
      int ready = poll(&lifetime, 1, 16);
      if(ready > 0)
         break;
      if(ready < 0 && errno != EINTR)
         result = 1;
   }

finished:
   st_console_destroy(console);
   if(display.ansi_io != NULL)
      fputs("\033[0m\033[?25h\r\n", stdout);
   munmap(mapping, sizeof(*mapping));
   return(result);
}

int main(int argc, char **argv)
{
   if(argc != 2 && (argc != 3 || strcmp(argv[2], "local") != 0))
      return(1);

   /* All descriptors past the inherited mapping belong to the door. Older
    * posix_spawn implementations do not have a close-from action. */
#if !defined(__APPLE__) && !defined(OD_HAVE_SPAWN_CLOSEFROM)
   long limit = sysconf(_SC_OPEN_MAX);
   for(int fd = OD_UNIX_DISPLAY_PIPE_FD + 1; fd < limit; ++fd)
      close(fd);
#endif

#ifdef OD_DISPLAY_QUARTZ
   if(strcmp(argv[1], "window") == 0 || strcmp(argv[1], "quartz") == 0)
      return(st_console_quartz_run_application(argc, argv, display_main));
#endif
   return(display_main(argc, argv));
}
