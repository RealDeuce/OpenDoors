#ifndef OD_DISPLAY_CONSOLE_H
#define OD_DISPLAY_CONSOLE_H

typedef struct ODDisplayConsole tODDisplayConsole;

typedef enum {
   kODDisplayTTY,
   kODDisplayWayland,
   kODDisplayX11,
   kODDisplayQuartz,
   kODDisplaySDL
} tODDisplayBackend;

tODDisplayConsole *ODDisplayConsoleOpen(tODDisplayBackend backend, int interactive);
/* A null screen retries pending output on an output-only terminal. */
int ODDisplayConsoleRender(tODDisplayConsole *console, const unsigned char *screen,
   unsigned column, unsigned row, int visible);
int ODDisplayConsoleReadKey(tODDisplayConsole *console, unsigned short *key);
void ODDisplayConsoleClose(tODDisplayConsole *console, int output_only_terminal);

#endif
