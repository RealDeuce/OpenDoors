/* Public bitmap API against the actual local st_console window. */

#include <stdlib.h>
#include "test_support.h"

#ifdef ODPLAT_WIN32
static HWND bitmap_window;
static unsigned window_count;

static BOOL CALLBACK find_window(HWND window, LPARAM unused)
{
   DWORD process;
   WCHAR name[32];

   (void)unused;
   GetWindowThreadProcessId(window, &process);
   if(process == GetCurrentProcessId() && GetClassNameW(window, name, 32)
      && lstrcmpW(name, L"STConsoleGDI") == 0)
   {
      bitmap_window = window;
      ++window_count;
   }
   return(TRUE);
}

static HWND only_window(void)
{
   bitmap_window = NULL;
   window_count = 0;
   EnumWindows(find_window, 0);
   return(window_count == 1 ? bitmap_window : NULL);
}

static COLORREF window_pixel(HWND window, int x, int y)
{
   HDC dc;
   COLORREF pixel;

   RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
   dc = GetDC(window);
   pixel = GetPixel(dc, x, y);
   ReleaseDC(window, dc);
   return(pixel);
}

static BOOL wait_for_pixel(HWND window, int x, int y, COLORREF color)
{
   unsigned attempt;
   for(attempt = 0; attempt < 100; ++attempt)
   {
      if(window_pixel(window, x, y) == color)
         return(TRUE);
      Sleep(10);
   }
   return(FALSE);
}

static BOOL wait_for_type(tODBitmap *bitmap, tODBitmapEvent *event,
   tODBitmapEventType type)
{
   unsigned attempt;
   for(attempt = 0; attempt < 32; ++attempt)
   {
      if(od_local_bitmap_wait(bitmap, event, 1000) != OD_BITMAP_OK)
         return(FALSE);
      if(event->type == type)
         return(TRUE);
   }
   return(FALSE);
}
#endif

int main(void)
{
   static BYTE pixels[644 * 200];
   tODBitmapColor palette[16] = {{0, 0, 0}, {0xcc, 0x20, 0x10}};
   const tODBitmapMode mode = {640, 200, 4, 3, OD_BITMAP_INDEX8, 16};
   const tODBitmapFrame frame = {pixels, sizeof(pixels), 644, palette};
   tODBitmap *bitmap;
   tODBitmap *second = NULL;
   tODBitmapEvent event;
   INT column;
   INT row;
   int result;
#ifdef ODPLAT_WIN32
   HWND window;
   RECT client;
   RECT original;
   COLORREF text_pixel;
   tODInputEvent text_key;
#endif

#ifdef ODPLAT_NIX
   if(getenv("DISPLAY") == NULL && getenv("WAYLAND_DISPLAY") == NULL)
      return(77);
#endif
   ODTestConfigureLocal();
   od_control.od_disable &= ~DIS_LOCAL_INPUT;
   od_control.od_silent_mode = FALSE;
   od_control.user_ansi = TRUE;
   od_init();
   od_disp_str("Bitmap text state");
   od_set_cursor(5, 7);
#ifdef ODPLAT_WIN32
   window = only_window();
   OD_TEST_CHECK(window != NULL);
   OD_TEST_CHECK(GetWindowRect(window, &original));
   OD_TEST_CHECK(GetClientRect(window, &client));
   text_pixel = window_pixel(window, 0, client.bottom - 1);
   OD_TEST_CHECK(text_pixel != CLR_INVALID);
#endif

   result = od_local_bitmap_open(&mode, &bitmap);
#ifdef ODPLAT_NIX
   if(result == OD_BITMAP_UNAVAILABLE)
   {
      od_exit(0, FALSE);
      return(77);
   }
#endif
   OD_TEST_CHECK(result == OD_BITMAP_OK);
   OD_TEST_CHECK(od_local_bitmap_open(&mode, &second) == OD_BITMAP_ERROR);
   OD_TEST_CHECK(second == NULL);
   memset(pixels, 1, sizeof(pixels));
   OD_TEST_CHECK(od_local_bitmap_present(bitmap, &frame) == OD_BITMAP_OK);
   pixels[643] = 255;
   OD_TEST_CHECK(od_local_bitmap_present(bitmap, &frame) == OD_BITMAP_OK);
   memset(pixels, 15, sizeof(pixels));
   palette[1].blue = 0xff;

#ifdef ODPLAT_WIN32
   OD_TEST_CHECK(only_window() == window);
   OD_TEST_CHECK(wait_for_pixel(window, client.right / 2, client.bottom / 2,
      RGB(0xcc, 0x20, 0x10)));
   OD_TEST_CHECK(SetWindowPos(window, NULL, 0, 0, 590, 480,
      SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
   OD_TEST_CHECK(GetClientRect(window, &client));
   OD_TEST_CHECK(wait_for_pixel(window, client.right / 2, client.bottom / 2,
      RGB(0xcc, 0x20, 0x10)));
   pixels[0] = 16;
   OD_TEST_CHECK(od_local_bitmap_present(bitmap, &frame) == OD_BITMAP_ERROR);
   OD_TEST_CHECK(wait_for_pixel(window, client.right / 2, client.bottom / 2,
      RGB(0xcc, 0x20, 0x10)));
   memset(pixels, 1, sizeof(pixels));
   OD_TEST_CHECK(od_local_bitmap_present(bitmap, &frame) == OD_BITMAP_OK);
   OD_TEST_CHECK(wait_for_pixel(window, client.right / 2, client.bottom / 2,
      RGB(0xcc, 0x20, 0xff)));
   OD_TEST_CHECK(PostMessageW(window, WM_CHAR, 'k', 0));
   OD_TEST_CHECK(wait_for_type(bitmap, &event, OD_BITMAP_CHARACTER));
   OD_TEST_CHECK(event.data.key == 'k');
   OD_TEST_CHECK(PostMessageW(window, WM_KEYDOWN, VK_F12, 0));
   OD_TEST_CHECK(wait_for_type(bitmap, &event, OD_BITMAP_EXTENDED_KEY));
   OD_TEST_CHECK(event.data.key == OD_KEY_F12);
   OD_TEST_CHECK(PostMessageW(window, WM_MOUSEMOVE, 0,
      MAKELPARAM(client.right / 2, client.bottom / 2)));
   OD_TEST_CHECK(wait_for_type(bitmap, &event, OD_BITMAP_MOUSE_MOVE));
   OD_TEST_CHECK(event.data.mouse.x >= 318 && event.data.mouse.x <= 321);
   OD_TEST_CHECK(event.data.mouse.y >= 98 && event.data.mouse.y <= 101);
   OD_TEST_CHECK(PostMessageW(window, WM_CLOSE, 0, 0));
   OD_TEST_CHECK(wait_for_type(bitmap, &event, OD_BITMAP_CLOSE));
   OD_TEST_CHECK(od_local_bitmap_wait(bitmap, &event, 0) == OD_BITMAP_ERROR);
#else
   do
   {
      result = od_local_bitmap_wait(bitmap, &event, 0);
   } while(result == OD_BITMAP_OK);
   OD_TEST_CHECK(result == OD_BITMAP_TIMEOUT);
   OD_TEST_CHECK(od_local_bitmap_wait(bitmap, &event, 60) == OD_BITMAP_TIMEOUT);
#endif
   od_local_bitmap_close(bitmap);
   od_get_cursor(&row, &column);
   OD_TEST_CHECK(row == 5 && column == 7);
#ifdef ODPLAT_WIN32
   OD_TEST_CHECK(only_window() == window);
   OD_TEST_CHECK(SetWindowPos(window, NULL, 0, 0, original.right - original.left,
      original.bottom - original.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
   OD_TEST_CHECK(GetClientRect(window, &client));
   OD_TEST_CHECK(wait_for_pixel(window, 0, client.bottom - 1, text_pixel));
   OD_TEST_CHECK(PostMessageW(window, WM_CHAR, 't', 0));
   OD_TEST_CHECK(od_get_input(&text_key, 1000, GETIN_NORMAL));
   OD_TEST_CHECK(text_key.EventType == EVENT_CHARACTER && text_key.chKeyPress == 't');
#endif
   OD_TEST_CHECK(od_local_bitmap_open(&mode, &bitmap) == OD_BITMAP_OK);
   od_exit(0, FALSE);
#ifdef ODPLAT_WIN32
   OD_TEST_CHECK(only_window() == NULL);
#endif
   return(0);
}
