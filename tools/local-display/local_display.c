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

#include "ODUnixDisplay.h"
#include "st_console.h"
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
   static const struct st_console_rect rectangle =
      {0, 0, OD_UNIX_DISPLAY_WIDTH, OD_UNIX_DISPLAY_HEIGHT};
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
   if(result == 0 && frame->visible)
      result = st_console_set_position(console, frame->column, frame->row);
   if(result == 0)
      result = st_console_set_cursor(console, frame->visible != 0,
         ST_CONSOLE_CURSOR_UNDERLINE);
   if(st_console_end_update(console) != 0 || result != 0)
      return(1);
   return(st_console_present(console) != 0);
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
   struct pollfd lifetime = {.fd = STDIN_FILENO, .events = POLLIN};
   tODUnixDisplayShared *mapping;
   st_console_t *console = NULL;
   struct st_console_event event;
   uint16_t font_id;
   struct stat state;
   int result = 0;
   (void)argc;

   if(strcmp(argv[1], "tty") == 0)
   {
      if(!isatty(STDOUT_FILENO))
         return(1);
      backends[0] = ST_CONSOLE_BACKEND_ANSI;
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
   else if(display.ansi_io == NULL)
      (void)st_console_set_title(console, "OpenDoors");
   while(result == 0)
   {
      while(st_console_event_try(console, &event) == 0)
      {
         if(event.type == ST_CONSOLE_EVENT_CLOSE)
            goto finished;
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
   if(argc != 2)
      return(1);

   /* All descriptors past the inherited mapping belong to the door. Older
    * posix_spawn implementations do not have a close-from action. */
#if !defined(__APPLE__) && !defined(OD_HAVE_SPAWN_CLOSEFROM)
   long limit = sysconf(_SC_OPEN_MAX);
   for(int fd = OD_UNIX_DISPLAY_MEMORY_FD + 1; fd < limit; ++fd)
      close(fd);
#endif

#ifdef OD_DISPLAY_QUARTZ
   if(strcmp(argv[1], "window") == 0 || strcmp(argv[1], "quartz") == 0)
      return(st_console_quartz_run_application(argc, argv, display_main));
#endif
   return(display_main(argc, argv));
}
