package native

/*
#include <OpenDoor.h>
#include <stdlib.h>
#include <string.h>
#if defined(ODPLAT_WIN32) && defined(OD_WIN32_STATIC)
#define OD_WINDOWS_CONSOLE
#include <ODStat.h>
#include "ODScrn.h"
#define HAS_CONSOLE 1
#else
#define HAS_CONSOLE 0
#endif

enum { POS, ATTR, PRINT, ADD_KEY, REMOVE_KEY, UPDATE, AGE, GET_STATUS, SET_STATUS, BOUNDS };
static int console_command(int op, int a, int b, char *data) {
#if HAS_CONSOLE
    switch (op) {
    case BOUNDS: {
        tODScrnTextInfo info;
        ODScrnGetTextInfo(&info);
        data[0] = info.winright - info.winleft;
        data[1] = info.winbottom - info.wintop;
        break;
    }
    case POS: ODScrnSetCursorPos(a+1, b+1); break;
    case ATTR: ODScrnSetAttribute(a); break;
    case PRINT: ODScrnDisplayBuffer(data, a); break;
    case ADD_KEY: ODStatAddKey(a); break;
    case REMOVE_KEY: ODStatRemoveKey(a); break;
    case UPDATE: ODStatForceStatusUpdate(); break;
    case AGE: ODStatGetUserAge(data); break;
    case GET_STATUS: memcpy(data, szStatusText, 80); break;
    case SET_STATUS: memcpy(szStatusText, data, 80); break;
    }
    return 0;
#else
    return ERR_UNSUPPORTED;
#endif
}

static int console_cells(int write, int l, int t, int r, int b, void *cells) {
#if HAS_CONSOLE
    int ok = write ? ODScrnPutText(l+1,t+1,r+1,b+1,cells)
                   : ODScrnGetText(l+1,t+1,r+1,b+1,cells);
    return ok ? 0 : ERR_PARAMETER;
#else
    return ERR_UNSUPPORTED;
#endif
}
*/
import "C"
import "unsafe"

const (
	ConsoleBounds    = C.BOUNDS
	ConsolePosition  = C.POS
	ConsoleAttribute = C.ATTR
	ConsolePrint     = C.PRINT
	ConsoleAddKey    = C.ADD_KEY
	ConsoleRemoveKey = C.REMOVE_KEY
	ConsoleUpdate    = C.UPDATE
	ConsoleAge       = C.AGE
	ConsoleGetStatus = C.GET_STATUS
	ConsoleSetStatus = C.SET_STATUS
)

func ConsoleCommand(op, x, y int, data []byte) int {
	return int(C.console_command(C.int(op), C.int(x), C.int(y), (*C.char)(unsafe.Pointer(unsafe.SliceData(data)))))
}

func ConsoleCells(write bool, l, t, r, b int, data []byte) int {
	return int(C.console_cells(flag(write), C.int(l), C.int(t), C.int(r), C.int(b), unsafe.Pointer(&data[0])))
}
