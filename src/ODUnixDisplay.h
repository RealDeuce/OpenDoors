#ifndef OD_UNIX_DISPLAY_H
#define OD_UNIX_DISPLAY_H

#include <stdatomic.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2,
   "The Unix display requires a lock-free shared slot index");

#define OD_UNIX_DISPLAY_WIDTH 80
#define OD_UNIX_DISPLAY_HEIGHT 25
#define OD_UNIX_DISPLAY_BYTES (OD_UNIX_DISPLAY_WIDTH * OD_UNIX_DISPLAY_HEIGHT * 2)
#define OD_UNIX_DISPLAY_READY 4u
#define OD_UNIX_DISPLAY_SLOT 3u
#define OD_UNIX_DISPLAY_MEMORY_FD 3

/* Each process owns one slot. An atomic exchange trades it for the third
 * slot. The door can replace an unread frame without touching the reader's
 * slot, and neither process holds a lock the other could die waiting for. */
typedef struct {
   unsigned char cells[OD_UNIX_DISPLAY_BYTES];
   unsigned char column;
   unsigned char row;
   unsigned char visible;
} tODUnixDisplayFrame;

typedef struct {
   atomic_uint pending;
   tODUnixDisplayFrame frames[3];
} tODUnixDisplayShared;

void ODUnixDisplayPublish(const void *cells, unsigned column, unsigned row,
   int visible);
void ODUnixDisplayStop(void);

#endif
