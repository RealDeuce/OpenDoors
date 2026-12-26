/* Retained VT frames are independent of the classic session screen. */
#define BUILDING_OPENDOORS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "OpenDoor.h"
#include "ODCore.h"
#include "ODSync.h"

typedef struct
{
   BOOL valid;
#ifdef ODPLAT_WIN32
   int backend;
#endif
   DWORD generation;
   WORD flags, columns, rows, left, top;
   tODGlyph *cells;
} tODFrameCache;

struct ODCanvas
{
   WORD columns, rows;
   tODGlyph *cells;
   tODFrameCache last[2];
   char packet[512];
};

static const tODGlyph blank = {32, 1, 7, 7, 0};

ODAPIDEF tODCanvas * ODCALL od_canvas_create(WORD columns, WORD rows)
{
   tODCanvas *c;
   DWORD count = (DWORD)columns * rows;
   size_t i;
   if(!columns || !rows) return NULL;
#ifdef ODPLAT_DOS
   if(count > 60000UL / (3 * sizeof(tODGlyph))) return NULL;
#else
   if(count > 1048576UL) return NULL;
#endif
   c = (tODCanvas *)calloc(1, sizeof(*c));
   if(!c) return NULL;
   c->cells = (tODGlyph *)calloc((size_t)count * 3, sizeof(tODGlyph));
   if(!c->cells)
   {
      free(c);
      return NULL;
   }
   c->columns = columns;
   c->rows = rows;
   c->last[0].cells = c->cells + (size_t)count;
   c->last[1].cells = c->last[0].cells + (size_t)count;
   for(i = 0; i < (size_t)count; ++i) c->cells[i] = blank;
   return c;
}

ODAPIDEF void ODCALL od_canvas_free(tODCanvas *c)
{
   if(!c) return;
   free(c->cells);
   free(c);
}

ODAPIDEF void ODCALL od_canvas_invalidate(tODCanvas *c, BOOL remote)
{
   if(c) c->last[remote ? 1 : 0].valid = FALSE;
}

ODAPIDEF BOOL ODCALL od_canvas_put(tODCanvas *c, WORD column, WORD row,
   const tODGlyph *glyph)
{
   tODGlyph *at;
   DWORD ch;
   if(!c || !glyph || column >= c->columns || row >= c->rows) return FALSE;
   if(glyph->width < 1 || glyph->width > 2 || glyph->width > c->columns - column)
      return FALSE;
   ch = glyph->scalar;
   if(ch < 32 || (ch >= 127 && ch < 160)) return FALSE;
   if(ch > 0x10ffffUL || (ch >= 0xd800UL && ch < 0xe000UL)) return FALSE;
   at = c->cells + (size_t)row * c->columns + column;
   /* Clear any half of a previous glyph falling outside the replacement. */
   if(!at->width) at[-1] = blank;
   if(at[glyph->width - 1].width == 2) at[glyph->width] = blank;
   *at = *glyph;
   if(glyph->width == 2)
   {
      at[1] = *glyph;
      at[1].width = 0;
   }
   return TRUE;
}

static void ODCanvasProject(const tODGlyph *in, WORD flags, BOOL edge, tODGlyph *out)
{
   int byte;
   *out = *in;
   if(flags & OD_CANVAS_INDEXED) out->attribute = 0;
   else out->foreground = out->background = 0;
   if(in->width == 2 && edge)
   {
      out->width = 1;
      out->scalar = ' ';
   }
   else if(in->width != 1 && !(flags & OD_CANVAS_WIDE))
   {
      out->width = 1;
      out->scalar = in->width ? '?' : ' ';
   }
   else if(!(flags & OD_CANVAS_UTF8))
   {
      byte = od_unicode_to_cp437(in->scalar);
      out->scalar = byte < 0 ? '?' : byte;
   }
}

static INT ODCanvasEncode(char *dst, DWORD ch, BOOL utf8)
{
   if(!utf8 || ch < 128)
   {
      dst[0] = (char)ch;
      return 1;
   }
   if(ch < 0x800)
   {
      dst[0] = (char)(0xc0 | (ch >> 6));
      dst[1] = (char)(0x80 | (ch & 63));
      return 2;
   }
   if(ch < 0x10000UL)
   {
      dst[0] = (char)(0xe0 | (ch >> 12));
      dst[1] = (char)(0x80 | ((ch >> 6) & 63));
      dst[2] = (char)(0x80 | (ch & 63));
      return 3;
   }
   dst[0] = (char)(0xf0 | (ch >> 18));
   dst[1] = (char)(0x80 | ((ch >> 12) & 63));
   dst[2] = (char)(0x80 | ((ch >> 6) & 63));
   dst[3] = (char)(0x80 | (ch & 63));
   return 4;
}

/* Each packet saves and restores cursor and rendition, with autowrap
 * disabled while painting. Any failed packet invalidates the entire cache. */
static BOOL ODCanvasFlush(tODFrameCache *a, tODTerminal *t, char *data, INT n)
{
   INT sent;
   memcpy(data + n, "\033[?7h\0338", 7);
   n += 7;
   if(a->flags & OD_CANVAS_REMOTE)
   {
      ++a->generation;
      return od_send(data, n, &sent, OD_NO_TIMEOUT) == OD_SEND_OK;
   }
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   ++a->generation;
   ++dwODLocalGeneration;
   return ODTerminalOutput(t, data, n, (a->flags & OD_CANVAS_UTF8) != 0);
#else
   (void)t;
   return FALSE;
#endif
}

#ifdef ODPLAT_WIN32
/* Some consoles accept the VT mode flag but print escape bytes literally.
 * Exercise a private, inactive buffer before writing to the visible one. */
static BOOL ODCanvasVT(void)
{
   DWORD count;
   COORD origin = {0,0};
   WCHAR first = 0;
   BOOL vt;
   HANDLE h = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CONSOLE_TEXTMODE_BUFFER, NULL);
   if(h == INVALID_HANDLE_VALUE) return FALSE;
   vt = SetConsoleMode(h, ENABLE_PROCESSED_OUTPUT | 4)
      && WriteConsoleW(h, L"\033[1;1HX", 7, &count, NULL)
      && ReadConsoleOutputCharacterW(h, &first, 1, origin, &count)
      && first == 'X';
   CloseHandle(h);
   return vt;
}

/* Classic consoles address UTF-16 cells with IBM attributes. The active
 * buffer may differ from the one inherited as standard output. */
static BOOL ODCanvasBuffer(tODCanvas *c, tODFrameCache *a, BOOL full)
{
   HANDLE h;
   CONSOLE_SCREEN_BUFFER_INFO info;
   CHAR_INFO line[128];
   COORD size, start = {0,0};
   SMALL_RECT area;
   tODGlyph g;
   unsigned x, y;
   size_t index;
   BOOL ok = FALSE;

   h = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   if(h == INVALID_HANDLE_VALUE) return FALSE;
   if(!GetConsoleScreenBufferInfo(h, &info)) goto done;
   size.Y = 1;
   for(y = 0; y < a->rows; ++y)
   {
      x = 0;
      while(x < a->columns)
      {
         size.X = 0;
         area.Left = (SHORT)(info.srWindow.Left + a->left + x);
         area.Top = area.Bottom = (SHORT)(info.srWindow.Top + a->top + y);
         while(x < a->columns && size.X < 128)
         {
            index = (size_t)y * c->columns + x;
            ODCanvasProject(&c->cells[index], a->flags & OD_CANVAS_UTF8,
               x + 1 == a->columns, &g);
            if(!full && !memcmp(&a->cells[index], &g, sizeof(g)))
            {
               ++x;
               break;
            }
            a->cells[index] = g;
            if(!(a->flags & OD_CANVAS_UTF8))
               g.scalar = od_cp437_to_unicode((BYTE)g.scalar);
            line[size.X].Char.UnicodeChar = (WCHAR)(g.scalar > 0xffff ? '?' : g.scalar);
            line[size.X++].Attributes = g.attribute;
            ++x;
         }
         if(!size.X) continue;
         area.Right = area.Left + size.X - 1;
         ++a->generation;
         ++dwODLocalGeneration;
         if(!WriteConsoleOutputW(h, line, size, start, &area)
            || area.Right - area.Left + 1 != size.X) goto done;
      }
   }
   ok = TRUE;
done:
   if(!CloseHandle(h)) ok = FALSE;
   return ok;
}
#endif

static BOOL ODCanvasDraw(tODCanvas *c, tODFrameCache *a, tODTerminal *t, BOOL full)
{
   static const unsigned ansi[8] = {0,4,2,6,1,5,3,7};
   char *s = c->packet;
   unsigned x, y, next, fg, bg;
   DWORD previous = 0, style;
   INT n = 0;
   size_t index;
   tODGlyph g;

#ifdef ODPLAT_WIN32
   if(!(a->flags & OD_CANVAS_REMOTE))
   {
      if(a->backend < 0) return ODCanvasBuffer(c,a,full);
   }
#endif
   for(y = 0; y < a->rows; ++y)
   {
      next = a->columns;
      for(x = 0; x < a->columns; ++x)
      {
         index = (size_t)y * c->columns + x;
         ODCanvasProject(&c->cells[index], a->flags, x + 1 == a->columns, &g);
         if(!full && !memcmp(&a->cells[index], &g, sizeof(g))) continue;
         a->cells[index] = g;
         if(!g.width) continue;
         /* Leave room for absolute coordinates, SGR, a scalar and trailer. */
         if(n > (INT)sizeof(c->packet) - 64)
         {
            if(!ODCanvasFlush(a,t,s,n)) return FALSE;
            n = 0;
         }
         if(!n)
         {
            memcpy(s, "\0337\033[?7l", 7);
            n = 7;
            next = a->columns;
            previous = 0xffffffffUL;
         }
         if(x != next)
            n += sprintf(s+n, "\033[%u;%uH", y+a->top+1, x+a->left+1);
         next = x + g.width;
         style = ((DWORD)g.foreground << 16) | ((DWORD)g.background << 8) | g.attribute;
         if(style != previous)
         {
            if(a->flags & OD_CANVAS_INDEXED)
               n += sprintf(s+n, "\033[0;38;5;%u;48;5;%um",
                  (unsigned)g.foreground, (unsigned)g.background);
            else
            {
               fg = ansi[g.attribute & 7] + ((g.attribute & 8) ? 90 : 30);
               bg = ansi[(g.attribute >> 4) & 7] + ((g.attribute & 128) ? 100 : 40);
               n += sprintf(s+n, "\033[0;%u;%um", fg, bg);
            }
            previous = style;
         }
         n += ODCanvasEncode(s+n, g.scalar, (a->flags & OD_CANVAS_UTF8) != 0);
      }
   }
   return !n || ODCanvasFlush(a,t,s,n);
}

/* Resolve the same viewport and local backend for queries and draws.
 * Probing the console does not invalidate the last painted frame. */
static WORD ODCanvasTarget(tODCanvas *c, tODTerminal *t, WORD flags,
   WORD *width, WORD *height)
{
   BOOL remote = (flags & OD_CANVAS_REMOTE) != 0;
   tODGeometry geometry;
   if(!c || (flags & ~15U)) return FALSE;
   if((flags & OD_CANVAS_WIDE) && !(flags & OD_CANVAS_UTF8)) return FALSE;
   if(t)
   {
      if(remote || !od_terminal_size(t, width, height)) return FALSE;
   }
   else
   {
      if(eODLifecycleState != kODLifecycleActive) return FALSE;
      if(remote)
      {
         if(!od_control.baud || !od_control.user_ansi || !od_get_geometry(&geometry))
            return FALSE;
         *width = geometry.columns;
         *height = geometry.rows;
      }
      else if(od_control.od_silent_mode || !od_physical_size(width, height))
         return FALSE;
   }

#ifdef ODPLAT_WIN32
   if(!remote)
   {
      tODFrameCache *a = &c->last[0];
      if(!a->backend) a->backend = ODCanvasVT() ? 1 : -1;
      if(a->backend < 0)
         return OD_CANVAS_AVAILABLE | ((flags & OD_CANVAS_UTF8) ? OD_CANVAS_BMP_ONLY : 0);
   }
#endif
   return OD_CANVAS_AVAILABLE | (flags & ~OD_CANVAS_REMOTE);
}

ODAPIDEF WORD ODCALL od_canvas_capabilities(tODCanvas *c, tODTerminal *t, WORD flags)
{
   WORD width, height;
   return ODCanvasTarget(c,t,flags,&width,&height);
}

ODAPIDEF BOOL ODCALL od_canvas_present(tODCanvas *c, tODTerminal *t, WORD flags)
{
   return od_canvas_present_at(c,t,flags,0,0);
}

ODAPIDEF BOOL ODCALL od_canvas_present_at(tODCanvas *c, tODTerminal *t,
   WORD flags, WORD left, WORD top)
{
   BOOL remote = (flags & OD_CANVAS_REMOTE) != 0;
   WORD width, height;
   DWORD generation;
   tODFrameCache *a;
   BOOL full;

   if(!ODCanvasTarget(c,t,flags,&width,&height)) return FALSE;
   generation = od_screen_generation(remote);
   a = &c->last[remote ? 1 : 0];
   width = left < width ? width - left : 0;
   height = top < height ? height - top : 0;
   if(width > c->columns) width = c->columns;
   if(height > c->rows) height = c->rows;
   full = !a->valid || generation != a->generation || a->flags != flags
      || a->columns != width || a->rows != height
      || a->left != left || a->top != top;
   a->valid = FALSE;
   a->generation = generation;
   a->flags = flags;
   a->left = left;
   a->top = top;
   a->columns = width;
   a->rows = height;
   if(!ODCanvasDraw(c,a,t,full)) return FALSE;
   /* Kernel output can interleave with a send. Repaint next time if we
    * observed any more output attempts than the packets just sent. */
   a->valid = a->generation == od_screen_generation(remote);
   return TRUE;
}
