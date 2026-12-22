#include <stddef.h>

#if defined(_WIN32) || defined(WIN32) || defined(__WIN32__)
/* Include the Windows SDK at its required default packing. */
#include <ws2tcpip.h>
#include <windows.h>
#ifdef __WATCOMC__
#pragma pack( __push, 2 )
#else
#pragma pack(push, 2)
#endif
typedef struct { BYTE tag; DWORD value; } BeforeOpenDoors;
#endif

#include "OpenDoor.h"

#ifdef ODPLAT_WIN32
typedef struct { BYTE tag; DWORD value; } AfterOpenDoors;
#ifdef __WATCOMC__
#pragma pack( __pop )
#else
#pragma pack(pop)
#endif
typedef char check_initial_pack[offsetof(BeforeOpenDoors, value) == 2 ? 1 : -1];
typedef char check_restored_pack[offsetof(AfterOpenDoors, value)
   == offsetof(BeforeOpenDoors, value) ? 1 : -1];
typedef char check_control_pack[offsetof(tODControl, od_com_rx_buf) == 73 ? 1 : -1];
#endif

#include "ODStat.h"

static DWORD (ODCALL * volatile pSaveScreenSize)(void) =
    od_save_screen_size;
static BOOL (ODCALL * volatile pSaveScreenEx)(void *, DWORD) =
    od_save_screen_ex;
static BOOL (ODCALL * volatile pRestoreScreenEx)(const void *, DWORD) =
    od_restore_screen_ex;

int main(void)
{
    return od_control_get() == &od_control && pSaveScreenSize != NULL
        && pSaveScreenEx != NULL && pRestoreScreenEx != NULL ? 0 : 1;
}
