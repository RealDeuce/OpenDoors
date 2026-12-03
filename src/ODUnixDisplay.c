/* Optional Unix operator display process. */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#define BUILDING_OPENDOORS

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "OpenDoor.h"
#include "ODUnixDisplay.h"

#ifndef OD_UNIX_DISPLAY_HELPER
#define OD_UNIX_DISPLAY_HELPER "/usr/local/libexec/opendoors-local-display"
#endif

extern char **environ;

static tODUnixDisplayShared *pDisplay;
static pid_t DisplayChild;
static int nDisplayPipe = -1;
static unsigned nWriteSlot;
static int bDisplayAttempted;

static int ODUnixDisplayMemory(void)
{
   static unsigned nSequence;
   char name[32];
   unsigned attempt;
   int fd;

   for(attempt = 0; attempt < 16; ++attempt)
   {
      snprintf(name, sizeof(name), "/od-%lx-%x", (unsigned long)getpid(),
         ++nSequence);
      fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
      if(fd != -1)
      {
         if(shm_unlink(name) == 0
            && ftruncate(fd, sizeof(tODUnixDisplayShared)) == 0)
            return(fd);
         close(fd);
         return(-1);
      }
      if(errno != EEXIST)
         break;
   }
   return(-1);
}

static pid_t ODUnixDisplaySpawn(const char *path, const char *mode,
   int reader, int memory)
{
   posix_spawn_file_actions_t actions;
   posix_spawnattr_t attributes;
   pid_t child;
   int result;
   char *args[] = {(char *)path, (char *)mode, NULL};

   if(posix_spawn_file_actions_init(&actions) != 0)
      return(0);
   result = posix_spawnattr_init(&attributes);
   if(result != 0)
   {
      posix_spawn_file_actions_destroy(&actions);
      return(0);
   }
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
   result = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_CLOEXEC_DEFAULT);
   if(result == 0)
#endif
      result = posix_spawn_file_actions_adddup2(&actions, reader, STDIN_FILENO);
   if(result == 0)
      result = posix_spawn_file_actions_adddup2(&actions, memory,
         OD_UNIX_DISPLAY_MEMORY_FD);
   if(result == 0 && strcmp(mode, "tty") != 0)
      result = posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO,
         "/dev/null", O_WRONLY, 0);
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
   if(result == 0 && strcmp(mode, "tty") == 0)
      result = posix_spawn_file_actions_addinherit_np(&actions, STDOUT_FILENO);
#endif
   if(result == 0)
      result = posix_spawn_file_actions_addopen(&actions, STDERR_FILENO,
         "/dev/null", O_WRONLY, 0);
#ifdef OD_HAVE_SPAWN_CLOSEFROM
   if(result == 0)
      result = posix_spawn_file_actions_addclosefrom_np(&actions,
         OD_UNIX_DISPLAY_MEMORY_FD + 1);
#endif
   if(result == 0)
      result = posix_spawn(&child, path, &actions, &attributes, args, environ);
   posix_spawnattr_destroy(&attributes);
   posix_spawn_file_actions_destroy(&actions);
   return(result == 0 ? child : 0);
}

static void ODUnixDisplayStart(void)
{
   const char *mode = getenv("OPENDOORS_LOCAL_DISPLAY");
   const char *path = getenv("OPENDOORS_LOCAL_DISPLAY_HELPER");
   int pipeEnds[2];
   int reader;
   int writer;
   int fd;
   int memory;
   void *mapping;

   if(mode == NULL)
      return;
   if(strcmp(mode, "tty") == 0)
   {
      if(od_control.od_com_method != COM_SOCKET || !isatty(STDOUT_FILENO))
         return;
   }
   else if(strcmp(mode, "window") != 0 && strcmp(mode, "x11") != 0
      && strcmp(mode, "wayland") != 0 && strcmp(mode, "quartz") != 0)
      return;
   if(path == NULL)
      path = OD_UNIX_DISPLAY_HELPER;
   if(path[0] != '/' || pipe(pipeEnds) != 0)
      return;

   reader = fcntl(pipeEnds[0], F_DUPFD_CLOEXEC, OD_UNIX_DISPLAY_MEMORY_FD + 1);
   writer = fcntl(pipeEnds[1], F_DUPFD_CLOEXEC, OD_UNIX_DISPLAY_MEMORY_FD + 1);
   close(pipeEnds[0]);
   close(pipeEnds[1]);
   if(reader == -1 || writer == -1)
   {
      if(reader != -1) close(reader);
      if(writer != -1) close(writer);
      return;
   }

   fd = ODUnixDisplayMemory();
   if(fd == -1)
      goto done_pipe;
   memory = fcntl(fd, F_DUPFD_CLOEXEC, OD_UNIX_DISPLAY_MEMORY_FD + 1);
   close(fd);
   if(memory == -1)
      goto done_pipe;
   mapping = mmap(NULL, sizeof(tODUnixDisplayShared), PROT_READ | PROT_WRITE,
      MAP_SHARED, memory, 0);
   if(mapping != MAP_FAILED)
   {
      pDisplay = mapping;
      atomic_init(&pDisplay->pending, 2u);
      nWriteSlot = 0;
      DisplayChild = ODUnixDisplaySpawn(path, mode, reader, memory);
      if(DisplayChild != 0)
         nDisplayPipe = writer;
      else
      {
         munmap(pDisplay, sizeof(*pDisplay));
         pDisplay = NULL;
      }
   }
   close(memory);

done_pipe:
   close(reader);
   if(nDisplayPipe == -1)
      close(writer);
}

void ODUnixDisplayPublish(const void *cells, unsigned column, unsigned row,
   int visible)
{
   tODUnixDisplayFrame *frame;
   pid_t result;

   if(!bDisplayAttempted)
   {
      bDisplayAttempted = 1;
      ODUnixDisplayStart();
   }
   if(DisplayChild == 0)
      return;
   result = waitpid(DisplayChild, NULL, WNOHANG);
   if(result == DisplayChild || (result == -1 && errno == ECHILD))
   {
      DisplayChild = 0;
      ODUnixDisplayStop();
      bDisplayAttempted = 1;
      return;
   }

   if(pDisplay == NULL)
      return;

   frame = &pDisplay->frames[nWriteSlot];
   memcpy(frame->cells, cells, sizeof(frame->cells));
   frame->column = (unsigned char)column;
   frame->row = (unsigned char)row;
   frame->visible = (unsigned char)(visible != 0);
   nWriteSlot = atomic_exchange_explicit(&pDisplay->pending,
      nWriteSlot | OD_UNIX_DISPLAY_READY, memory_order_acq_rel)
      & OD_UNIX_DISPLAY_SLOT;
}

void ODUnixDisplayStop(void)
{
   const struct timespec delay = {0, 10000000};
   unsigned attempt;
   pid_t result;

   if(nDisplayPipe != -1)
   {
      close(nDisplayPipe);
      nDisplayPipe = -1;
   }
   if(pDisplay != NULL)
   {
      munmap(pDisplay, sizeof(*pDisplay));
      pDisplay = NULL;
   }
   for(attempt = 0; DisplayChild != 0 && attempt < 20; ++attempt)
   {
      result = waitpid(DisplayChild, NULL, WNOHANG);
      if(result == DisplayChild || (result == -1 && errno != EINTR))
         DisplayChild = 0;
      else
         nanosleep(&delay, NULL);
   }
   bDisplayAttempted = DisplayChild != 0;
}
