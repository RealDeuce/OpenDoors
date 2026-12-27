/* OpenDoors Online Software Programming Toolkit
 * (C) Copyright 1991 - 1999 by Brian Pirie.
 *
 * Oct-2001 door32.sys/socket modifications by Rob Swindell (www.synchro.net)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 *
 *
 *        File: ODInEx2.c
 *
 * Description: Performs OpenDoors initialization and shutdown operations
 *              (od_init() and od_exit()), including drop file I/O. This
 *              module is broken into two files, ODInEx1.c and ODInEx2.c.
 *
 *   Revisions: Date          Ver   Who  Change
 *              ---------------------------------------------------------------
 *              Oct 13, 1994  6.00  BP   New file header format.
 *              Oct 21, 1994  6.00  BP   Further isolated com routines.
 *              Oct 29, 1994  6.00  BP   New EXITINFO.BBS timelimit writing.
 *              Nov 01, 1994  6.00  BP   New directory access functions.
 *              Dec 09, 1994  6.00  BP   Standardized coding style.
 *              Dec 13, 1994  6.00  BP   Remove include of dir.h.
 *              Dec 31, 1994  6.00  BP   Add DIR_ATTRIB_ARCH in file search.
 *              Dec 31, 1994  6.00  BP   Move _mt_init to new func in odplat.c
 *              Jan 01, 1995  6.00  BP   _waitdrain() -> ODWaitDrain().
 *              Aug 19, 1995  6.00  BP   32-bit portability.
 *              Nov 11, 1995  6.00  BP   Removed register keyword.
 *              Nov 14, 1995  6.00  BP   Added include of odscrn.h.
 *              Nov 16, 1995  6.00  BP   Removed oddoor.h, added odcore.h.
 *              Nov 17, 1995  6.00  BP   Use new input queue mechanism.
 *              Dec 30, 1995  6.00  BP   Added ODCALL for calling convention.
 *              Jan 01, 1996  6.00  BP   Added od_disable_dtr, DIS_DTR_DISABLE.
 *              Jan 04, 1996  6.00  BP   tODInQueueEvent -> tODInputEvent.
 *              Jan 19, 1996  6.00  BP   Don't use atexit() under Win32.
 *              Jan 21, 1996  6.00  BP   Try DTR disable sequence twice.
 *              Jan 21, 1996  6.00  BP   Use ODScrnShowMessage().
 *              Jan 23, 1996  6.00  BP   Added od_exiting.
 *              Jan 23, 1996  6.00  BP   Use ODProcessExit() instead of exit().
 *              Jan 30, 1996  6.00  BP   Replaced od_yield() with od_sleep().
 *              Jan 30, 1996  6.00  BP   Add ODInQueueGetNextEvent() timeout.
 *              Jan 31, 1996  6.00  BP   Support new SFDOORS.DAT format.
 *              Feb 02, 1996  6.00  BP   Added RA 2.50 EXITINFO.BBS support.
 *              Feb 09, 1996  6.00  BP   Correctly translate RA 2.x sex field.
 *              Feb 19, 1996  6.00  BP   Changed version number to 6.00.
 *              Feb 23, 1996  6.00  BP   Make DTR disable code shared.
 *              Mar 03, 1996  6.10  BP   Begin version 6.10.
 *              Mar 06, 1996  6.10  BP   Added TRIBBS.SYS support.
 *              Mar 27, 1996  6.10  BP   Added WCNODEID to
 *              Jan 13, 1997  6.10  BP   Fixes for Door32 support.
 *              Oct 19, 2001  6.20  RS   Added TCP/IP socket (telnet) support.
 *              Aug 10, 2003  6.23  SH   *nix support
 */

#define BUILDING_OPENDOORS

#include <errno.h>
#ifdef HAS_INTTYPES_H
#include <inttypes.h>
typedef uint32_t tODPrintUInt32;
#else
#define PRIu32 "lu"
typedef unsigned long tODPrintUInt32;
#endif
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#include "OpenDoor.h"
#include "ODStr.h"
#include "ODCore.h"
#include "ODGen.h"
#include "ODCom.h"
#include "ODPlat.h"
#include "ODTypes.h"
#include "ODScrn.h"
#include "ODVScrn.h"
#include "ODInQue.h"
#include "ODKrnl.h"
#include "ODInEx.h"
#include "ODRsv.h"
#include "ODUtil.h"
#ifdef ODPLAT_WIN32
#include "ODFrame.h"
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#endif
#ifdef ODPLAT_NIX
#include <sys/stat.h>
#include <unistd.h>
#endif


/* Time difference leeway for door information files to be considered to */
/* have been written during the same exit (door execution session).      */
#define DROPFILE_TIME_LEEWAY 10

/* Maximum length of modem response string. */
#define MAX_RESPONSE_LEN 40

/* Maximum time to wait for modem response string, in milliseconds. */
#define RESPONSE_TIMEOUT 2000


/* Environment variables that specify directories where drop files may be */
/* found.                                                                 */
static char *apszEnvVarNames[] =
{
   "RA",
   "QUICK",
   "PCB",
   "BBS",
   "WCNODEID",
   "SBBSNODE",
};
#define NUM_DIR_ENV_VARS DIM(apszEnvVarNames)


/* Local helper functions. */
static INT ODSearchInDir(char **papszFileNames, INT nNumFileNames,
   char **ppszFound, char *pszDirectory);

typedef struct tODDropFileWriter
{
   FILE *pFile;
   INT nErrorCode;
   int nRuntimeError;
} tODDropFileWriter;

BOOL ODCALL ODDropFileOpen(tODDropFileWriter *pWriter,
   const char *pszPath, const char *pszMode);
BOOL ODCALL ODDropFileWrite(tODDropFileWriter *pWriter,
   const void *pData, size_t nSize);
void ODVCALL ODTextDropFileWrite(tODDropFileWriter *pWriter,
   const char *pszFormat, ...);
BOOL ODCALL ODDropFileClose(tODDropFileWriter *pWriter);

static void ODDropFileRecordWriteFailure(tODDropFileWriter *pWriter);


/* Converts a valid, nondecreasing pair of timestamps to elapsed minutes. */
BOOL ODCALL ODGetElapsedMinutes(DWORD *pdwMinutes, time_t nStartTime,
   time_t nEndTime)
{
   if(pdwMinutes == NULL || nStartTime == (time_t)-1
      || nEndTime == (time_t)-1 || nEndTime < nStartTime)
   {
      return(FALSE);
   }

   return(ODDWordDivide(pdwMinutes, NULL, nEndTime - nStartTime, 60L));
}


/* All three candidate paths are owned allocations. On failure transfer
 * the affected one to the process-lifetime result before releasing paths. */
INT odPrimaryReason;
static const char *writebackPath;
static INT writebackIssue, writebackReason;

/* The host may already have reused the node directory. Check both the
 * primary and the actual return target, including every opaque byte. */
BOOL ODHostSame(const char *path, const tODHostImage *image)
{
   FILE *file = fopen(path,"rb");
   size_t i;
   BOOL same;
   INT reason;
   if(!file) return FALSE;
   errno = 0;
   for(i = 0; i < image->size; ++i)
      if(fgetc(file) != image->data[i]) break;
   same = i == image->size && fgetc(file) == EOF;
   reason = ferror(file) ? (errno ? errno : EIO) : 0;
   fclose(file);
   errno = reason;
   if(reason) return FALSE;
   return same;
}

/* Compare canonical projections of the initial and final control blocks.
 * Copy every unchanged line (or binary byte) from the actual input. Never
 * extend a shorter variant or discard an unrecognized suffix. */
INT ODMergeReturn(const tODHostImage *image, FILE *before, FILE *after,
   FILE *output, BOOL binary)
{
   size_t pos = 0, start, length;
   char old[258], current[258];
   INT changed = 0;
   while(pos < image->size)
   {
      const BYTE *bytes = image->data + pos;
      if(binary)
      {
         int a = fgetc(before), b = fgetc(after);
         if(a != b)
         {
            if(a == EOF || b == EOF) return -1;
            current[0] = (char)b;
            bytes = (const BYTE *)current;
            changed = 1;
         }
         ++pos;
         length = 1;
      }
      else
      {
         char *a = fgets(old,sizeof(old),before);
         char *b = fgets(current,sizeof(current),after);
         if(!a || !b)
         {
            if(a != b) return -1;
            length = image->size - pos;
            pos = image->size;
         }
         else
         {
            start = pos;
            while(pos < image->size && image->data[pos] != '\n') ++pos;
            length = pos - start;
            if(length && bytes[length-1] == '\r') --length;
            if(strcmp(old,current))
            {
               size_t n = strlen(current);
               if(current[n-1] != '\n') return -1;
               --n;
               if(n && current[n-1] == '\r') --n;
               if(fwrite(current,1,n,output) != n) return -1;
               changed = 1;
               bytes += length;
               length = 0;
            }
            if(pos < image->size) ++pos;
            length = (size_t)(image->data + pos - bytes);
         }
      }
      if(fwrite(bytes,1,length,output) != length) return -1;
   }
   if(ferror(before) || ferror(after)) return -1;
   return changed;
}

BOOL ODCommitReturn(const char *path, const tODHostImage *image,
   FILE *before, FILE *after, BOOL binary)
{
   char *temp;
   FILE *output;
   INT result, reason;
   const char *changed = NULL;
   errno = 0;
   if(fseek(before,0,SEEK_SET) || fseek(after,0,SEEK_SET)) return FALSE;
   temp = (char *)malloc(strlen(path)+10);
   if(!temp) return FALSE;
   sprintf(temp,"%s.od-new",path);
#if defined(ODPLAT_DOS) || defined(ODPLAT_DOS32)
   /* Use two unused sibling names on systems without replace-rename. */
   {
      char *dot = temp + strlen(path);
      while(dot > temp && dot[-1] != '.' && dot[-1] != '\\' && dot[-1] != '/') --dot;
      if(dot == temp || dot[-1] != '.') { free(temp); return FALSE; }
      strcpy(dot,"OD$");
   }
   output = ODFileAccessMode(temp,0) ? fopen(temp,"wb") : NULL;
#else
#ifdef ODPLAT_WIN32
   /* The legacy Microsoft CRT does not implement the C11 "x" mode. */
   {
      int fd = _open(temp, _O_WRONLY|_O_BINARY|_O_CREAT|_O_EXCL,
         _S_IREAD|_S_IWRITE);
      output = fd < 0 ? NULL : _fdopen(fd,"wb");
      if(!output && fd >= 0)
      {
         reason = errno;
         _close(fd);
         remove(temp);
         errno = reason;
      }
   }
#else
   output = fopen(temp,"wbx");
#endif
#endif
   if(!output) { reason = errno; free(temp); errno = reason; return FALSE; }
#ifdef ODPLAT_NIX
   {
      struct stat original;
      /* Restrict the empty staging file before writing any caller data.
       * Replacing a symlink would disconnect the host from its record. */
      if(lstat(path,&original) || !S_ISREG(original.st_mode) ||
         fchmod(fileno(output),original.st_mode & 0777))
         result = -1;
      else
         result = ODMergeReturn(image,before,after,output,binary);
   }
#else
   result = ODMergeReturn(image,before,after,output,binary);
#endif
   reason = errno;
   if(fclose(output)) { reason = errno; result = -1; }
   if(!ODHostSame(szDropFilePath,&odPrimary)) changed = szDropFilePath;
   else if(image != &odPrimary && !ODHostSame(path,image)) changed = path;
   if(changed)
   {
      reason = errno;
      writebackPath = changed;
      od_control.od_error = ERR_FILEOPEN;
      result = -1;
   }
   if(result > 0)
   {
#ifdef ODPLAT_WIN32
      if(!MoveFileExA(temp,path,MOVEFILE_REPLACE_EXISTING)) result = -1;
#else
#ifdef ODPLAT_NIX
      if(rename(temp,path)) result = -1;
#else
      char *backup = (char *)malloc(strlen(temp)+1);
      if(!backup) result = -1;
      else
      {
         strcpy(backup,temp);
         backup[strlen(backup)-1] = '~';
         if(!ODFileAccessMode(backup,0) || rename(path,backup)) result = -1;
         else if(rename(temp,path)) { rename(backup,path); result = -1; }
         else remove(backup);
         free(backup);
      }
#endif
#endif
      reason = errno;
   }
   if(result <= 0) remove(temp);
   free(temp);
   errno = reason;
   return result >= 0;
}

static tODControl *odWriteState;
static FILE *initialProjection;

BOOL ODCALL ODDropFileOpen(tODDropFileWriter *pWriter,
   const char *pszPath, const char *pszMode)
{
   pWriter->pFile = odWriteState ? tmpfile() : fopen(pszPath,pszMode);
   pWriter->nErrorCode = ERR_NONE;
   pWriter->nRuntimeError = 0;
   if(pWriter->pFile == NULL)
   {
      pWriter->nErrorCode = ERR_FILEOPEN;
      pWriter->nRuntimeError = errno;
      od_control.od_error = ERR_FILEOPEN;
      return(FALSE);
   }
   return(TRUE);
}


/* Retains the first output failure for a drop-file stream. */
static void ODDropFileRecordWriteFailure(tODDropFileWriter *pWriter)
{
   if(pWriter->nErrorCode == ERR_NONE)
   {
      pWriter->nErrorCode = ERR_GENERALFAILURE;
      pWriter->nRuntimeError = errno;
   }
}


/* Writes one binary block, suppressing output after the first failure. */
BOOL ODCALL ODDropFileWrite(tODDropFileWriter *pWriter,
   const void *pData, size_t nSize)
{
   if(pWriter->nErrorCode != ERR_NONE)
   {
      return(FALSE);
   }

   if(fwrite(pData, 1, nSize, pWriter->pFile) != nSize)
   {
      ODDropFileRecordWriteFailure(pWriter);
      return(FALSE);
   }
   return(TRUE);
}


/* Writes one field or line, retaining the first failure and suppressing all
 * later output for the same file. */
void ODVCALL ODTextDropFileWrite(tODDropFileWriter *pWriter,
   const char *pszFormat, ...)
{
   va_list ArgumentList;

   if(pWriter->nErrorCode != ERR_NONE)
   {
      return;
   }

   va_start(ArgumentList, pszFormat);
   if(vfprintf(pWriter->pFile, pszFormat, ArgumentList) < 0)
   {
      ODDropFileRecordWriteFailure(pWriter);
   }
   va_end(ArgumentList);
}


/* Commits and closes a drop file, reporting the first write or close
 * failure after ensuring that the stream is no longer owned. */
BOOL ODCALL ODDropFileClose(tODDropFileWriter *pWriter)
{
   if(pWriter->pFile == NULL)
   {
      if(pWriter->nErrorCode != ERR_NONE)
      {
         od_control.od_error = pWriter->nErrorCode;
         errno = pWriter->nRuntimeError;
      }
      return(FALSE);
   }

   if(odWriteState && pWriter->nErrorCode == ERR_NONE)
   {
      BOOL binary = odWriteState->od_extended_info;
      if(odWriteState == odHostControl)
      {
         initialProjection = pWriter->pFile;
         pWriter->pFile = NULL;
         return TRUE;
      }
      if(!initialProjection || !ODCommitReturn(binary ? szExitinfoBBSPath : szDropFilePath,
         binary ? &odCompanion : &odPrimary, initialProjection, pWriter->pFile, binary))
      {
         if(od_control.od_error == ERR_FILEOPEN)
         {
            pWriter->nErrorCode = ERR_FILEOPEN;
            pWriter->nRuntimeError = errno;
         }
         else ODDropFileRecordWriteFailure(pWriter);
      }
   }
   if(fclose(pWriter->pFile) != 0 && pWriter->nErrorCode == ERR_NONE)
   {
      pWriter->nErrorCode = ERR_GENERALFAILURE;
      pWriter->nRuntimeError = errno;
   }
   pWriter->pFile = NULL;

   if(pWriter->nErrorCode != ERR_NONE)
   {
      od_control.od_error = pWriter->nErrorCode;
      errno = pWriter->nRuntimeError;
      return(FALSE);
   }
   return(TRUE);
}

/* Currently, the following functions are only used in the Win32 version. */
#ifdef ODPLAT_WIN32
static BOOL ODSendModemCommand(char *pszCommand, int nRetries);
static BOOL ODSendModemCommandOnce(char *pszCommand);
static BOOL ODWaitForString(char *pszResponse, tODMilliSec ResponseTimeout);
static void ODAPISleep(tODMilliSec Milliseconds);
#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
static void ODDiagnosticMessage(const char *pszText, const char *pszTitle);
#endif
#endif /* ODPLAT_WIN32 */

#ifdef OD_DIAGNOSTICS
static char szDebugWorkString[500] = "";
#endif /* OD_DIAGNOSTICS */



/* This process has one session. Unlike od_control, the saved scalars
 * remain readable in the exit hook and after native teardown. */
static tODExitInfo exitInfo;
static BOOL bExitInfoReady;

/* The before-exit snapshot precedes host accounting. Publish its result
 * separately so a carrier loss cannot mask a failed return. */
#ifdef ODPLAT_WIN32
static volatile LONG writebackError = -1;
#else
#ifdef ODPLAT_NIX
static _Atomic int writebackError = -1;
#else
static INT writebackError = -1;
#endif
#endif

ODAPIDEF INT ODCALL od_get_writeback_info(const char **path, INT *issue, INT *reason)
{
#ifdef ODPLAT_WIN32
   INT code = (INT)InterlockedCompareExchange(&writebackError, -1, -1);
#else
   INT code = writebackError;
#endif
   if(code < 0) return code;
   if(path) *path = writebackPath;
   if(issue) *issue = writebackIssue;
   if(reason) *reason = writebackReason;
   return code;
}

ODAPIDEF const tODExitInfo * ODCALL od_get_exit_info(void)
{
   return bExitInfoReady ? &exitInfo : NULL;
}

ODAPIDEF BOOL ODCALL od_set_silent(BOOL silent)
{
   if(eODLifecycleState != kODLifecycleActive || bExitInfoReady)
   {
      od_control.od_error = ERR_GENERALFAILURE;
      return FALSE;
   }
   od_control.od_silent_mode = silent != FALSE;
   return TRUE;
}

/* Compare after the before-exit hook. Preserve deliberate live edits. */
static void ODRestoreOverrides(void)
{
   WORD fields = odOverrides.fields;
   if((fields & OD_OVERRIDE_COLUMNS) && od_control.user_screenwidth == odOverrides.columns)
      od_control.user_screenwidth = odOriginal.columns;
   if((fields & OD_OVERRIDE_ROWS) && od_control.user_screen_length == odOverrides.rows)
      od_control.user_screen_length = odOriginal.rows;
   if((fields & OD_OVERRIDE_SECURITY) && od_control.user_security == odOverrides.security)
      od_control.user_security = odOriginal.security;
   if((fields & OD_OVERRIDE_NODE) && od_control.od_node == odOverrides.node)
      od_control.od_node = odOriginal.node;
   /* Restore the whole mode only if the door left all three flags alone. */
   if((fields & OD_OVERRIDE_GRAPHICS) && od_control.user_ansi == odOverrides.ansi
      && od_control.user_avatar == odOverrides.avatar
      && od_control.user_rip == odOverrides.rip)
   {
      od_control.user_ansi = odOriginal.ansi;
      od_control.user_avatar = odOriginal.avatar;
      od_control.user_rip = odOriginal.rip;
   }
   if((fields & OD_OVERRIDE_USERNAME) && !strcmp(od_control.user_name, odOverrides.name))
      strcpy(od_control.user_name, odOriginal.name);
   if((fields & OD_OVERRIDE_LOCATION) && !strcmp(od_control.user_location, odOverrides.location))
      strcpy(od_control.user_location, odOriginal.location);
   if((fields & OD_OVERRIDE_BBSNAME) && !strcmp(od_control.system_name, odOverrides.system))
      strcpy(od_control.system_name, odOriginal.system);
}


/* ----------------------------------------------------------------------------
 * od_exit()
 *
 * Shuts down OpenDoors operations. Normally, the program is exited as soon
 * as OpenDoors is shutdown.
 *
 * Parameters: nErrorLevel - Result code to exit program with.
 *
 *             bTermCall   - TRUE to disconnect the user before exiting,
 *                           FALSE to leave the user connected.
 *
 *     Return: void
 */
ODAPIDEF void ODCALL od_exit(INT nErrorLevel, BOOL bTermCall)
{
   BYTE btCount;
   tODDropFileWriter TextDropFile;
   char editedNumber[6];
   long centiseconds;
   char *account = odSourceNumber;
   tODDropFileWriter BinaryDropFile;
   time_t nMaxTime;
   /* A nested no-exit request can finish in a later call. */
   static time_t nDoorEndTime;
   void *pWindow = NULL;
   DWORD dwActiveMinutes;
   static BOOL bExiting = FALSE;
   BOOL bNestedAPI;
   BOOL bReturnToCaller;
   BOOL bWriteDropFiles;
   INT16 priorError;
#ifdef OD_THREAD_SUPPORT
   unsigned nSavedAPILevel;
#endif

   /* Log function entry if running in trace mode */
   TRACE(TRACE_API, "od_exit()");

#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
   if(od_control.od_internal_debug)
   {
      ODDiagnosticMessage("Starting up od_exit()", "OpenDoors Diagnostics");
   }
#endif

   /* The first exit request wins. */
   if(eODLifecycleState == kODLifecycleInitializing)
   {
      if(!bODExitRequestedDuringInitialization)
      {
         nODPendingExitErrorLevel = nErrorLevel;
         bODPendingExitTermCall = bTermCall;
         bODExitRequestedDuringInitialization = TRUE;
      }
      return;
   }
   if(eODLifecycleState == kODLifecycleExitPending
      || eODLifecycleState == kODLifecycleTerminal)
   {
      od_control.od_error = ERR_GENERALFAILURE;
      return;
   }

   /* If this is a recursive od_exit() call, then ignore it. */
   if(bExiting)
   {
      return;
   }
   bExiting = TRUE;

   /* If user called od_exit() before doing anything else, then we first */
   /* initialize OpenDoors in order to shutdown and exit.                */
   if(!bODInitialized)
   {
      nODPendingExitErrorLevel = nErrorLevel;
      bODPendingExitTermCall = bTermCall;
      bODExitRequestedDuringInitialization = TRUE;
      od_init();
   }
   if(!bODInitialized || eODLifecycleState == kODLifecycleTerminal)
   {
      bExiting = FALSE;
      return;
   }
   bNestedAPI = ODSyncAPIIsNested();
   OD_API_ENTRY();

   if(!bODExitPrologueComplete)
   {
      /* Update remaining time. */
      od_control.user_timelimit += od_control.od_maxtime_deduction;

      /* A deadline-free launcher session has no BBS balance to adjust. */
      nDoorEndTime = time(NULL);
      if((!bLauncherSession || bLauncherDeadlineSet)
         && ODGetElapsedMinutes(&dwActiveMinutes, nStartupUnixTime, nDoorEndTime))
      {
         od_control.user_time_used += ((nInitialRemaining
            - od_control.user_timelimit) - (int)dwActiveMinutes);
      }

   /* Reset to original bps rate that was stored in drop file */
      od_control.baud = dwFileBPS;

      /* Capture once, before callbacks, deferred teardown and restoration
       * of session-only overrides can change the live control fields. */
      exitInfo.reason = btExitReason;
      exitInfo.errorlevel = nErrorLevel;
      exitInfo.hangup = bTermCall;
      exitInfo.minutes_remaining = od_control.user_timelimit;
      exitInfo.ansi = od_control.user_ansi;
      exitInfo.rip = od_control.user_rip;
      bExitInfoReady = TRUE;

   /* If function hook is defined. */
      if(od_control.od_before_exit != NULL)
      {
         /* Then call it. */
         OD_CALL_CLIENT((*od_control.od_before_exit)());
      }

      nODPendingExitErrorLevel = nErrorLevel;
      bODPendingExitTermCall = bTermCall;
      bODPendingExitNoExit = od_control.od_noexit;
      bODExitPrologueComplete = TRUE;

      /* In no-exit mode an exit raised inside another public call is
       * finalized by that call's outermost API-exit boundary. */
      if(od_control.od_noexit && bNestedAPI)
      {
         eODLifecycleState = kODLifecycleExitPending;
#ifdef ODPLAT_WIN32
         if(ODPlatGetWindowsSubsystem() == kODWindowsSubsystemGUI)
            ODFrameRequestShutdown(hFrameThread);
#endif
         bExiting = FALSE;
         OD_API_EXIT();
         return;
      }
   }

   bReturnToCaller = bODPendingExitNoExit;
   eODLifecycleState = kODLifecycleFinalizing;

   /* The before-exit hook may need the reservation. Release it before the
    * remainder of shutdown can block or terminate the process. */
   ODReserveSessionShutdown();

   if(bTermCall && od_control.od_hanging_up != NULL)
   {
      pWindow = ODScrnShowMessage(od_control.od_hanging_up, 0);
   }
   else if(!bTermCall)
   {
      pWindow = ODScrnShowMessage(od_control.od_exiting, 0);
   }

   if(szOriginalDir != NULL)
   {
      ODDirChangeCurrent(szOriginalDir);
      free(szOriginalDir);
      szOriginalDir=NULL;
   }

   ODRestoreOverrides();
   priorError = od_control.od_error;
   od_control.od_error = ERR_NONE;
   errno = 0;
   /* Preserve the full source field, including padding, unless the door
    * changed the legacy WORD. Do not alter the launch snapshot. */
   if(odWildcat.lines && !(od_control.od_disable & DIS_WRITEBACK))
      ODWriteWildcat(bTermCall,nDoorEndTime);
   /* Project both states through the same serializer. Only the differences
    * are eligible for return. Never synthesize a missing host file. */
   odWriteState = odHostControl ? odHostControl : &od_control;
   for(;;)
   {
      if(odWriteState->user_num != odProjectedNumber)
      {
         sprintf(editedNumber, "%u", (unsigned)odWriteState->user_num);
         account = editedNumber;
      }
      bWriteDropFiles = !(odWriteState->od_disable & DIS_WRITEBACK);
      if(odWriteState->od_extended_info)     /* Update EXITINFO.BBS, if applicable */
      {
         if(bWriteDropFiles && ODDropFileOpen(&BinaryDropFile, szExitinfoBBSPath, "r+b"))
         {
            switch(odWriteState->od_info_type)
            {
               case RA2EXITINFO:
                  pRA2ExitInfoRecord->baud = (unsigned int)odWriteState->baud;
                  pRA2ExitInfoRecord->num_calls = odWriteState->system_calls;
                  ODStringCToPascal(pRA2ExitInfoRecord->last_caller,35,odWriteState->system_last_caller);
                  ODStringCToPascal(pRA2ExitInfoRecord->sLastHandle,35,odWriteState->system_last_handle);
                  ODStringCToPascal(pRA2ExitInfoRecord->start_date,8,odWriteState->timelog_start_date);
                  memcpy(pRA2ExitInfoRecord->busyperhour,
                     odWriteState->timelog_busyperhour,
                     sizeof(pRA2ExitInfoRecord->busyperhour));
                  memcpy(pRA2ExitInfoRecord->busyperday,
                     odWriteState->timelog_busyperday,
                     sizeof(pRA2ExitInfoRecord->busyperday));
                  ODStringCToPascal(pRA2ExitInfoRecord->name,35,odWriteState->user_name);
                  ODStringCToPascal(pRA2ExitInfoRecord->location,25,odWriteState->user_location);
                  ODStringCToPascal(pRA2ExitInfoRecord->organisation,50,odWriteState->user_org);
                  for(btCount=0;btCount<3;++btCount)
                     ODStringCToPascal(pRA2ExitInfoRecord->address[btCount],50,odWriteState->user_address[btCount]);
                  ODStringCToPascal(pRA2ExitInfoRecord->handle,35,odWriteState->user_handle);
                  ODStringCToPascal(pRA2ExitInfoRecord->comment,80,odWriteState->user_comment);
                  pRA2ExitInfoRecord->password_crc=odWriteState->user_pwd_crc;
                  ODStringCToPascal(pRA2ExitInfoRecord->dataphone,15,odWriteState->user_dataphone);
                  ODStringCToPascal(pRA2ExitInfoRecord->homephone,15,odWriteState->user_homephone);
                  ODStringCToPascal(pRA2ExitInfoRecord->lasttime,5,odWriteState->user_lasttime);
                  ODStringCToPascal(pRA2ExitInfoRecord->lastdate,8,odWriteState->user_lastdate);
                  pRA2ExitInfoRecord->attrib=odWriteState->user_attribute;
                  pRA2ExitInfoRecord->attrib2=odWriteState->user_attrib2;
                  /* tODControl can have padding between disk fields. */
                  memcpy(pRA2ExitInfoRecord->flags, odWriteState->user_flags,
                     sizeof(odWriteState->user_flags));
                  pRA2ExitInfoRecord->credit = odWriteState->user_net_credit;
                  pRA2ExitInfoRecord->pending = odWriteState->user_pending;
                  pRA2ExitInfoRecord->posted = odWriteState->user_messages;
                  pRA2ExitInfoRecord->sec=odWriteState->user_security;
                  pRA2ExitInfoRecord->lastread=odWriteState->user_lastread;
                  memcpy(&pRA2ExitInfoRecord->nocalls,&odWriteState->user_numcalls,29);
                  pRA2ExitInfoRecord->group=odWriteState->user_group;
                  memcpy(&pRA2ExitInfoRecord->combinedrecord,&odWriteState->user_combinedrecord,200);
                  ODStringCToPascal(pRA2ExitInfoRecord->firstcall,8,odWriteState->user_firstcall);
                  ODStringCToPascal(pRA2ExitInfoRecord->birthday,8,odWriteState->user_birthday);
                  ODStringCToPascal(pRA2ExitInfoRecord->subdate,8,odWriteState->user_subdate);
                  pRA2ExitInfoRecord->screenwidth = (BYTE)(MIN(255, odWriteState->user_screenwidth));
                  pRA2ExitInfoRecord->language=odWriteState->user_language;
                  pRA2ExitInfoRecord->dateformat=odWriteState->user_date_format;
                  ODStringCToPascal(pRA2ExitInfoRecord->forwardto,35,odWriteState->user_forward_to);
                  pRA2ExitInfoRecord->msgarea = odWriteState->user_msg_area;
                  pRA2ExitInfoRecord->filearea = odWriteState->user_file_area;
                  pRA2ExitInfoRecord->default_protocol = (BYTE)odWriteState->user_protocol;
                  pRA2ExitInfoRecord->file_group = odWriteState->user_file_group;
                  pRA2ExitInfoRecord->last_dob_check = odWriteState->user_last_birthday_check;
                  pRA2ExitInfoRecord->xirecord = odWriteState->user_xi_record;
                  pRA2ExitInfoRecord->msg_group = odWriteState->user_msg_group;
                  pRA2ExitInfoRecord->sex = (odWriteState->user_sex == 'M') ? 1 : 2;
                  pRA2ExitInfoRecord->btAttribute3=odWriteState->user_attrib3;
                  ODStringCToPascal(pRA2ExitInfoRecord->sPassword,15,odWriteState->user_password);
                  pRA2ExitInfoRecord->status=odWriteState->event_status;
                  ODStringCToPascal(pRA2ExitInfoRecord->starttime,5,odWriteState->event_starttime);
                  memcpy(&pRA2ExitInfoRecord->errorlevel,&odWriteState->event_errorlevel,3);
                  ODStringCToPascal(pRA2ExitInfoRecord->lasttimerun,8,odWriteState->event_last_run);
                  memcpy(&pRA2ExitInfoRecord->netmailentered,&odWriteState->user_netmailentered,2);
                  ODStringCToPascal(pRA2ExitInfoRecord->logintime,5,odWriteState->user_logintime);
                  ODStringCToPascal(pRA2ExitInfoRecord->logindate,8,odWriteState->user_logindate);
                  pRA2ExitInfoRecord->timelimit = odWriteState->user_timelimit;
                  pRA2ExitInfoRecord->loginsec = (DWORD)odWriteState->user_loginsec;
                  memcpy(&pRA2ExitInfoRecord->userrecord,&odWriteState->user_num,8);
                  ODStringCToPascal(pRA2ExitInfoRecord->timeofcreation,5,odWriteState->user_timeofcreation);
                  pRA2ExitInfoRecord->logonpasswordcrc=odWriteState->user_logon_pwd_crc;
                  pRA2ExitInfoRecord->wantchat=odWriteState->user_wantchat;
                  pRA2ExitInfoRecord->deducted_time=odWriteState->user_deducted_time;
                  for(btCount=0;btCount<50;++btCount)
                     ODStringCToPascal(pRA2ExitInfoRecord->menustack[btCount],8,odWriteState->user_menustack[btCount]);
                  pRA2ExitInfoRecord->menustackpointer=odWriteState->user_menustackpointer;
                  memcpy(&pRA2ExitInfoRecord->error_free,&odWriteState->user_error_free,3);
                  ODStringCToPascal(pRA2ExitInfoRecord->emsi_crtdef,40,odWriteState->user_emsi_crtdef);
                  ODStringCToPascal(pRA2ExitInfoRecord->emsi_protocols,40,odWriteState->user_emsi_protocols);
                  ODStringCToPascal(pRA2ExitInfoRecord->emsi_capabilities,40,odWriteState->user_emsi_capabilities);
                  ODStringCToPascal(pRA2ExitInfoRecord->emsi_requests,40,odWriteState->user_emsi_requests);
                  ODStringCToPascal(pRA2ExitInfoRecord->emsi_software,40,odWriteState->user_emsi_software);
                  memcpy(&pRA2ExitInfoRecord->hold_attr1,&odWriteState->user_hold_attr1,3);
                  ODStringCToPascal(pRA2ExitInfoRecord->page_reason,77,odWriteState->user_reasonforchat);
                  if(bRAStatus)
                  {
                     pRA2ExitInfoRecord->status_line = btCurrentStatusLine + 1;
                  }

                  ODStringCToPascal(pRA2ExitInfoRecord->last_cost_menu,9,odWriteState->user_last_cost_menu);
                  pRA2ExitInfoRecord->menu_cost_per_min=odWriteState->user_menu_cost;
                  pRA2ExitInfoRecord->has_rip=odWriteState->user_rip;
                  pRA2ExitInfoRecord->btRIPVersion=odWriteState->user_rip_ver;

                  ODExitInfoRA2Endian(pRA2ExitInfoRecord, FALSE);
                  (void)ODDropFileWrite(&BinaryDropFile, pRA2ExitInfoRecord,
                     sizeof(tRA2ExitInfoRecord));
                  break;

               case EXITINFO:
                  ODStringCToPascal(pExitInfoRecord->bbs.ra.timeofcreation,5,odWriteState->user_timeofcreation);
                  ODStringCToPascal(pExitInfoRecord->bbs.ra.logonpassword,15,odWriteState->user_logonpassword);
                  pExitInfoRecord->bbs.ra.wantchat=odWriteState->user_wantchat;

                  if(!ODWriteExitInfoPrimitive(BinaryDropFile.pFile,476))
                  {
                     ODDropFileRecordWriteFailure(&BinaryDropFile);
                  }
                  break;


               case RA1EXITINFO:
                  pExtendedExitInfo->deducted_time=odWriteState->user_deducted_time;

                  for(btCount=0;btCount<50;++btCount)
                  {
                     ODStringCToPascal(pExtendedExitInfo->menustack[btCount],8,odWriteState->user_menustack[btCount]);
                  }

                  pExtendedExitInfo->menustackpointer=odWriteState->user_menustackpointer;
                  ODStringCToPascal(pExtendedExitInfo->userhandle,35,odWriteState->user_handle);
                  ODStringCToPascal(pExtendedExitInfo->comment,80,odWriteState->user_comment);
                  ODStringCToPascal(pExtendedExitInfo->firstcall,8,odWriteState->user_firstcall);
                  memcpy(pExtendedExitInfo->combinedrecord,odWriteState->user_combinedrecord,25);
                  ODStringCToPascal(pExtendedExitInfo->birthday,8,odWriteState->user_birthday);
                  ODStringCToPascal(pExtendedExitInfo->subdate,8,odWriteState->user_subdate);
                  pExtendedExitInfo->screenwidth = (BYTE)(MIN(255, odWriteState->user_screenwidth));
                  pExtendedExitInfo->msgarea = (BYTE)odWriteState->user_msg_area;
                  pExtendedExitInfo->filearea = (BYTE)odWriteState->user_file_area;
                  pExtendedExitInfo->language=odWriteState->user_language;
                  pExtendedExitInfo->dateformat=odWriteState->user_date_format;
                  ODStringCToPascal(pExtendedExitInfo->forwardto,35,odWriteState->user_forward_to);
                  memcpy(&pExtendedExitInfo->error_free,&odWriteState->user_error_free,3);
                  ODStringCToPascal(pExtendedExitInfo->emsi_crtdef,40,odWriteState->user_emsi_crtdef);
                  ODStringCToPascal(pExtendedExitInfo->emsi_protocols,40,odWriteState->user_emsi_protocols);
                  ODStringCToPascal(pExtendedExitInfo->emsi_capabilities,40,odWriteState->user_emsi_capabilities);
                  ODStringCToPascal(pExtendedExitInfo->emsi_requests,40,odWriteState->user_emsi_requests);
                  ODStringCToPascal(pExtendedExitInfo->emsi_software,40,odWriteState->user_emsi_software);
                  memcpy(&pExtendedExitInfo->hold_attr1,&odWriteState->user_hold_attr1,3);

                  ODStringCToPascal(pExitInfoRecord->bbs.ra.timeofcreation,5,odWriteState->user_timeofcreation);
                  ODStringCToPascal(pExitInfoRecord->bbs.ra.logonpassword,15,odWriteState->user_logonpassword);
                  pExitInfoRecord->bbs.ra.wantchat=odWriteState->user_wantchat;

                  if(!ODWriteExitInfoPrimitive(BinaryDropFile.pFile,476))
                  {
                     ODDropFileRecordWriteFailure(&BinaryDropFile);
                  }
                  ODExitInfoExtendedEndian(pExtendedExitInfo, FALSE);
                  (void)ODDropFileWrite(&BinaryDropFile, pExtendedExitInfo, 1017);
                  break;


               case QBBS275EXITINFO:
                  pExitInfoRecord->elapsed=nInitialElapsed;
                  pExitInfoRecord->bbs.qbbs.qwantchat=odWriteState->user_wantchat;
                  pExitInfoRecord->bbs.qbbs.gosublevel=odWriteState->user_menustackpointer;
                  for(btCount=0;btCount<pExitInfoRecord->bbs.qbbs.gosublevel;++btCount)
                  {
                     ODStringCToPascal(pExitInfoRecord->bbs.qbbs.menustack[btCount],8,odWriteState->user_menustack[btCount]);
                  }
                  ODStringCToPascal(pExitInfoRecord->bbs.qbbs.menu,8,odWriteState->user_menustack[odWriteState->user_menustackpointer]);
                  pExitInfoRecord->bbs.qbbs.externlogoff = odWriteState == &od_control && bTermCall ? 1 : 0;
                  pExitInfoRecord->bbs.qbbs.ripactive = odWriteState->user_rip ? 1 : 0;

                  /* 903-byte compatibility records insert a language byte before RIP. */
                  if(odCompanion.size == 903)
                  {
                     BYTE *bytes = (BYTE *)pExitInfoRecord;
                     bytes[703] = bytes[702];
                     bytes[702] = odCompanion.data[702];
                  }
                  if(!ODWriteExitInfoPrimitive(BinaryDropFile.pFile,sizeof(*pExitInfoRecord)))
                  {
                     ODDropFileRecordWriteFailure(&BinaryDropFile);
                  }
            }

            (void)ODDropFileClose(&BinaryDropFile);
         }

      }


      switch(bWriteDropFiles ? odWriteState->od_info_type : NO_DOOR_FILE)
      {
         case DOORSYS_GAP:
         case DOORSYS_WILDCAT:
            if(odWildcat.path) break;
            if(!ODDropFileOpen(&TextDropFile, szDropFilePath, "w"))
            {
               break;
            }
            if(szOriginalCommLine[0])
               ODTextDropFileWrite(&TextDropFile,"%s",szOriginalCommLine);
            else if(odWriteState->baud==0L)
            {
               ODTextDropFileWrite(&TextDropFile,"COM0:\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"COM%d:\n",odWriteState->port+1);
            }
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[0]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[1]);
            ODTextDropFileWrite(&TextDropFile,"%u\n",odWriteState->od_node);
            switch(btDoorSYSLock)
            {
               case 0:
                  ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->baud);
                  break;
               case 1:
                  ODTextDropFileWrite(&TextDropFile,"N\n");
                  break;
               case 2:
                  ODTextDropFileWrite(&TextDropFile,"Y\n");
            }
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[3]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[4]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[5]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[22]);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_name);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_location);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_homephone);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_dataphone);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_password);
            ODTextDropFileWrite(&TextDropFile,"%u\n",odWriteState->user_security);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_numcalls);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_lastdate);
            ODTextDropFileWrite(&TextDropFile,"%ld\n",odWriteState->user_timelimit*60L + odSecondsResidue/100);
            ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->user_timelimit);
            if(odWriteState->user_rip)
            {
               ODTextDropFileWrite(&TextDropFile,"RIP\n");
            }
            else if(odWriteState->user_ansi)
            {
               ODTextDropFileWrite(&TextDropFile,"GR\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"NG\n");
            }
            ODTextDropFileWrite(&TextDropFile,"%u\n",(unsigned)odWriteState->user_screen_length);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[8]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[9]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[10]);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_subdate);
            ODTextDropFileWrite(&TextDropFile,"%s\n",account);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[6]);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_uploads);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_downloads);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_todayk);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[21]);


            if(odWriteState->od_info_type==DOORSYS_WILDCAT)
            {
               ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_birthday);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[11]);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[12]);
               ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->sysop_name);
               ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_handle);
               ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->event_starttime);
               if(odWriteState->user_error_free)
                  ODTextDropFileWrite(&TextDropFile,"Y\n");
               else
                  ODTextDropFileWrite(&TextDropFile,"N\n");
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[7]);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[13]);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[14]);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[15]);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[16]);
               ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_logintime);
               ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_lasttime);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[18]);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[19]);
               ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_upk);
               ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_downk);
               ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_comment);
               ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[20]);
               ODTextDropFileWrite(&TextDropFile,"%u\n",odWriteState->user_messages);
               if(odWildcat.tail)
                  ODTextDropFileWrite(&TextDropFile,"%s",odWildcat.tail);
            }

            (void)ODDropFileClose(&TextDropFile);
            break;


         case DOORSYS_DRWY:
            if(odWildcat.path) break;
            if(!ODDropFileOpen(&TextDropFile, szDropFilePath, "w"))
            {
               break;
            }
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_name);

            if(odWriteState->baud==0L)
            {
               ODTextDropFileWrite(&TextDropFile,"-1\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->port+1);
            }

            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->baud);

            ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->user_timelimit);

            if(odWriteState->user_ansi)
            {
               ODTextDropFileWrite(&TextDropFile,"G\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"M\n");
            }

            (void)ODDropFileClose(&TextDropFile);
            break;


         case SFDOORSDAT:
            if(!ODDropFileOpen(&TextDropFile, szDropFilePath, "w"))
            {
               break;
            }

            ODTextDropFileWrite(&TextDropFile,"%s\n",account);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_name);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_password);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[0]);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->baud);
            ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->port+1);
            ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->user_timelimit);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[13]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[14]);
            if(odWriteState->user_ansi)
            {
               ODTextDropFileWrite(&TextDropFile,"TRUE\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"FALSE\n");
            }
            ODTextDropFileWrite(&TextDropFile,"%u\n",odWriteState->user_security);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_uploads);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_downloads);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[1]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[2]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[3]);
            if(odWriteState->sysop_next)
            {
               ODTextDropFileWrite(&TextDropFile,"TRUE\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"FALSE\n");
            }
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[4]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[5]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[6]);
            if(odWriteState->user_error_free)
            {
               ODTextDropFileWrite(&TextDropFile,"TRUE\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"FALSE\n");
            }

            ODTextDropFileWrite(&TextDropFile,"%u\n",odWriteState->user_msg_area);
            ODTextDropFileWrite(&TextDropFile,"%u\n",odWriteState->user_file_area);
            ODTextDropFileWrite(&TextDropFile,"%u\n",odWriteState->od_node);

            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[10]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[11]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[12]);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_todayk);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_upk);
            ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->user_downk);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_homephone);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_location);
            if(apszDropFileInfo[15][0]!='\0')
            {
               ODTextDropFileWrite(&TextDropFile, "%s", apszDropFileInfo[15]);
               ODTextDropFileWrite(&TextDropFile, odWriteState->user_rip ? "TRUE\n" : "FALSE\n");
               ODTextDropFileWrite(&TextDropFile, odWriteState->user_wantchat ? "TRUE\n"
                  : "FALSE\n");
               ODTextDropFileWrite(&TextDropFile, "%s", apszDropFileInfo[17]);
               ODTextDropFileWrite(&TextDropFile, "%d\n", odWriteState->od_com_irq);
               ODTextDropFileWrite(&TextDropFile, "%d\n", odWriteState->od_com_address);
               ODTextDropFileWrite(&TextDropFile, "%s", apszDropFileInfo[18]);
            }
            (void)ODDropFileClose(&TextDropFile);
            break;


         case CHAINTXT:
            if(!ODDropFileOpen(&TextDropFile, szDropFilePath, "w"))
            {
               break;
            }
            ODTextDropFileWrite(&TextDropFile,"%s\n",account);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_handle);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_name);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_callsign);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[0]);
            ODTextDropFileWrite(&TextDropFile,"%c\n",odWriteState->user_sex);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[1]);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_lastdate);
            ODTextDropFileWrite(&TextDropFile,"%u\n",(unsigned)odWriteState->user_screenwidth);
            ODTextDropFileWrite(&TextDropFile,"%u\n",(unsigned)odWriteState->user_screen_length);
            ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->user_security);
            ODTextDropFileWrite(&TextDropFile,"%d\n",bIsSysop);
            ODTextDropFileWrite(&TextDropFile,"%d\n",bIsCoSysop);
            ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->user_ansi);
            if(odWriteState->baud==0L)
            {
               ODTextDropFileWrite(&TextDropFile,"0\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"1\n");
            }
            centiseconds = odWriteState->user_timelimit*6000L + odSecondsResidue;
            ODTextDropFileWrite(&TextDropFile,"    %s%ld.%02ld\n",
               centiseconds < 0 ? "-" : "", labs(centiseconds)/100, labs(centiseconds)%100);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[3]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[4]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[5]);
            if(odWriteState->baud==0L)
            {
               ODTextDropFileWrite(&TextDropFile,"KB\n");
            }
            else
            {
               ODTextDropFileWrite(&TextDropFile,"%" PRIu32 "\n",(tODPrintUInt32)odWriteState->baud);
            }
            ODTextDropFileWrite(&TextDropFile,"%d\n",odWriteState->port+1);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[6]);
            ODTextDropFileWrite(&TextDropFile,"%s\n",odWriteState->user_password);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[2]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[7]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[8]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[9]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[10]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[11]);
            ODTextDropFileWrite(&TextDropFile,"%s",apszDropFileInfo[12]);
            (void)ODDropFileClose(&TextDropFile);
            break;

         case TRIBBSSYS:
            if(!ODDropFileOpen(&TextDropFile, szDropFilePath, "w"))
            {
               break;
            }
            ODTextDropFileWrite(&TextDropFile,"%s\n",account);
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->user_name);
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->user_password);
            ODTextDropFileWrite(&TextDropFile, "%u\n", odWriteState->user_security);
            ODTextDropFileWrite(&TextDropFile, "%c\n", odWriteState->user_expert ? 'Y' : 'N');
            ODTextDropFileWrite(&TextDropFile, "%c\n", odWriteState->user_ansi ? 'Y' : 'N');
            ODTextDropFileWrite(&TextDropFile, "%d\n", odWriteState->user_timelimit);
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->user_homephone);
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->user_location);
            odWriteState->user_birthday[2] = '/';
            odWriteState->user_birthday[5] = '/';
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->user_birthday);
            ODTextDropFileWrite(&TextDropFile, "%d\n", odWriteState->od_node);
            ODTextDropFileWrite(&TextDropFile, "%d\n", odWriteState->port + 1);
            ODTextDropFileWrite(&TextDropFile, "%" PRIu32 "\n", (tODPrintUInt32)odWriteState->od_connect_speed);
            ODTextDropFileWrite(&TextDropFile, "%" PRIu32 "\n", (tODPrintUInt32)odWriteState->baud);
            ODTextDropFileWrite(&TextDropFile, "%c\n", (odWriteState->od_com_flow_control
               == COM_RTSCTS_FLOW) ? 'Y' : 'N');
            ODTextDropFileWrite(&TextDropFile, "%c\n", odWriteState->user_error_free ? 'Y' : 'N');
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->system_name);
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->sysop_name);
            ODTextDropFileWrite(&TextDropFile, "%s\n", odWriteState->user_handle);
            ODTextDropFileWrite(&TextDropFile, "%c\n", odWriteState->user_rip ? 'Y' : 'N');
            (void)ODDropFileClose(&TextDropFile);
            break;
      }

      if(odWriteState == &od_control) break;
      odWriteState = &od_control;
   }
   if(od_control.od_error != ERR_NONE)
   {
      writebackReason = errno;
      if(!odHostControl)
      {
         writebackPath = szDropFilePath;
         writebackReason = odPrimaryReason;
      }
      else if(odWildcat.path && od_control.od_error == ERR_FILEOPEN)
         writebackPath = odWildcat.path;
      if(writebackPath)
         writebackIssue = writebackReason && writebackReason != ENOENT ?
            OD_WRITEBACK_IO : OD_WRITEBACK_STALE;
      else
      {
         writebackIssue = OD_WRITEBACK_IO;
         writebackPath = odWildcat.path ? odWildcat.path :
            (od_control.od_extended_info ? szExitinfoBBSPath : szDropFilePath);
      }
      if(writebackPath == szDropFilePath) szDropFilePath = NULL;
      else if(writebackPath == odWildcat.path) odWildcat.path = NULL;
      else szExitinfoBBSPath = NULL;
   }
#ifdef ODPLAT_WIN32
   InterlockedExchange(&writebackError, od_control.od_error);
#else
   writebackError = od_control.od_error;
#endif
   if(od_control.od_error == ERR_NONE) od_control.od_error = priorError;
   odWriteState = NULL;
   if(initialProjection) fclose(initialProjection);
   initialProjection = NULL;
   if(od_control.od_extended_info)
   {
      free(pRA2ExitInfoRecord);
      pRA2ExitInfoRecord = NULL;
      free(pExitInfoRecord);
      pExitInfoRecord = NULL;
      free(pExtendedExitInfo);
      pExtendedExitInfo = NULL;
   }
   free(odHostControl);
   odHostControl = NULL;
   free(odPrimary.data);
   odPrimary.data = NULL;
   free(odCompanion.data);
   odCompanion.data = NULL;
   ODReleaseDropPaths();

   /* Deallocate temporary strings. */
   for(btCount=0;btCount<25;++btCount)
   {
      free(apszDropFileInfo[btCount]);
   }
   if(pszLauncherStorage != NULL)
   {
      free(pszLauncherStorage);
      pszLauncherStorage = NULL;
      pszLauncherUserID = NULL;
   }

   /* If logfile system is active. */
   if(pfLogClose != NULL)
   {
      /* Then close the logfile. */
      (void)(*pfLogClose)(nErrorLevel);
   }

   /* The restored drop-file baud can be nonzero even when a local
    * session never opened a port. */
   if(bTermCall && od_control.baud && hSerialPort != NULL)
   {
      BOOL bCarrier;

      /* Wait up to ten seconds for bufffer to drain. */
      ODWaitDrain(10000);

      /* Wait up to five seconds for no carrier */
#ifdef OD_THREAD_SUPPORT
      nSavedAPILevel = ODSyncAPIRelease();
#endif
      /* Borrowed streams have no modem control lines. */
      if(ODComSetDTR(hSerialPort, FALSE) == kODRCSuccess)
      {
         nMaxTime = time(NULL) + 5L;

         do
         {
            ODComCarrier(hSerialPort, &bCarrier);
#ifdef OD_THREAD_SUPPORT
            if(bCarrier) ODThreadSleep(10);
#endif
         } while(bCarrier && time(NULL) <= nMaxTime);

         /* Raise DTR signal again. */
         ODComSetDTR(hSerialPort, TRUE);
      }
#ifdef OD_THREAD_SUPPORT
      ODSyncAPIReacquire(nSavedAPILevel);
#endif
   }
   else
   {
      /* Even a restored zero baud can have an open socket. */
      ODCoreFlushOutput(bTermCall ? 10000 : OD_NO_TIMEOUT);
   }

   /* In Win32 version, disable DTR before closing serial port, if */
   /* required.                                                    */
#ifdef ODPLAT_WIN32
   /* If we are operating in remote mode, and we should not hangup on the */
   /* caller ...                                                          */
   if(!bTermCall && od_control.baud && hSerialPort != NULL)
   {
      ODInExDisableDTR();
   }
#endif /* ODPLAT_WIN32 */

   /* Remove the message that indicates we are in the process of exiting */
   /* or hanging up.                                                     */
   ODScrnRemoveMessage(pWindow);

#if !defined(ODPLAT_WIN32)
   /* Reset output area boundary to the entire screen. */
#ifdef ODPLAT_NIX
   ODScrnSetBoundary(1, 1, (BYTE)nODScrnWidth, (BYTE)nODScrnHeight);
#else
   ODScrnSetBoundary(1, 1, 80, 25);
#endif

   /* Reset text color. */
   ODScrnSetAttribute(0x07);

   /* Clear screen if neccesary. */   
   if(od_control.od_clear_on_exit)
   {
      ODScrnClear();
   }
   else
   {
      ODScrnSetCursorPos(1, 1);
   }
#endif /* !ODPLAT_WIN32 */
#ifdef ODPLAT_WIN32
   if(ODPlatGetWindowsSubsystem() == kODWindowsSubsystemConsole)
   {
      ODScrnSetBoundary(1, 1, (BYTE)nODScrnWidth, (BYTE)nODScrnHeight);
      ODScrnSetAttribute(0x07);
      if(od_control.od_clear_on_exit)
         ODScrnClear();
      else
         ODScrnSetCursorPos(1, 1);
      ODScrnPublish();
   }
#endif

   /* Drop the API nesting level while stopping and joining the Windows UI. */
#ifdef OD_THREAD_SUPPORT
   nSavedAPILevel = ODSyncAPIRelease();
#endif

#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
   if(od_control.od_internal_debug)
   {
      ODDiagnosticMessage("Terminating user-interface threads",
         "OpenDoors Diagnostics");
   }
#endif

#ifdef ODPLAT_WIN32
   /* Stop the only producer of deferred UI changes before destroying the
    * queue and its mutex. */
   if(ODPlatGetWindowsSubsystem() == kODWindowsSubsystemGUI)
      ODFrameShutdown(&hFrameThread);
#endif /* ODPLAT_WIN32 */

   /* Shutdown the OpenDoors kernel. */
   ODKrnlShutdown();

#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
   if(od_control.od_internal_debug)
   {
      ODDiagnosticMessage("Shutting down local screen",
         "OpenDoors Diagnostics");
   }
#endif
   /* Shutdown OpenDoors local screen module. */
   ODSessionScreenShutdown();
   ODScrnShutdown();

#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
   if(od_control.od_internal_debug)
   {
      ODDiagnosticMessage("Performing any final serial port deallocation",
         "OpenDoors Diagnostics");
   }
#endif
   /* Release the allocated port regardless of the restored baud rate. */
   if(hSerialPort != NULL)
   {
      /* Close serial port. */
      ODComClose(hSerialPort);

      /* Deallocate serial port object. */
      ODComFree(hSerialPort);
   }

#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
   if(od_control.od_internal_debug)
   {
      ODDiagnosticMessage("Deallocating common queue",
         "OpenDoors Diagnostics");
   }
#endif
   /* Deallocate input buffer. */
   ODInQueueFree(hODInputQueue);

#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
   if(od_control.od_internal_debug)
   {
      ODDiagnosticMessage("Going to inactive mode", "OpenDoors Diagnostics");
   }
#endif

#ifdef OD_THREAD_SUPPORT
   ODSyncAPIReacquire(nSavedAPILevel);
#endif

   /* OpenDoors is no longer active. */
   bODInitialized = FALSE;
   hSerialPort = NULL;
   hODInputQueue = NULL;
   eODLifecycleState = kODLifecycleTerminal;
   bODExitPrologueComplete = FALSE;

   /* od_exit() is no longer active. */
   bExiting = FALSE;

   /* If the client does not want a call to od_exit() to shutdown the */
   /* application, but just to shutdown OpenDoors, then return now.   */
   if(bReturnToCaller)
   {
      OD_API_EXIT();
      return;
   }

   /* If exit() has already been called, then do not call it again. */
   if(bPreOrExit)
   {
      OD_API_EXIT();
      return;
   }

#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
   if(od_control.od_internal_debug)
   {
      ODDiagnosticMessage("Terminating process", "OpenDoors Diagnostics");
   }
#endif
   /* Exit with appropriate errorlevel. */
   ODProcessExit(nErrorLevel);
}


/* ----------------------------------------------------------------------------
 * ODSearchForDropFile()
 *
 * Searches for a door information (drop) file, given a list of possible drop
 * file names. Search the configured directory first. Unless an explicit
 * override limits the search, try the current directory and then the
 * directories specified by recognized environment variables.
 *
 * If a directory contains more than one supported dropfile, the choice of
 * drop files is narrowed to the most recently written file, and any files
 * written in the ten seconds before that file was written. Of these files,
 * the file with the highest priority (based on its position in the list of
 * possible drop file names) is selected. This heuristic attempts to ignore
 * any "old" drop files that may still be hanging around from another
 * program or another login session, while still choosing the file with the
 * most information.
 *
 * Parameters: papszFileNames - Array of possible drop file names.
 *
 *             nNumFilesNames - The number of names in papszFileNames.
 *
 *             ppszFound      - Receives an allocated path on success.
 *                              The caller releases it with free().
 *
 *     Return: Index in the array of the file that was found, or -1 if no
 *             potential drop file was found.
 */
INT ODSearchForDropFile(char **papszFileNames, INT nNumFileNames,
   char **ppszFound)
{
   BYTE btCount;
   char *configured = ODConfiguredDropPath();
   char *pszEnvVarSetting;
   INT nResult;

   ASSERT(papszFileNames != NULL);
   ASSERT(nNumFileNames > 0);
   ASSERT(ppszFound != NULL);

   if(configured[0])
   {
      if((nResult = ODSearchInDir(papszFileNames, nNumFileNames, ppszFound,
         configured)) != -1)
      {
         return(nResult);
      }
   }

   if(odOverrides.fields & OD_OVERRIDE_DROP) return(-1);

   /* Next, look for the drop file(s) in the current directory. */
   if((nResult = ODSearchInDir(papszFileNames, nNumFileNames, ppszFound,
      "."DIRSEP_STR)) != -1)
   {
      return(nResult);
   }

   /* Look through array of environment variables, checking whether any of */
   /* them specify the name of a directory in which a drop file can be     */
   /* found.                                                               */
   ASSERT(DIM(apszEnvVarNames) == NUM_DIR_ENV_VARS);
   for(btCount = 0; btCount < NUM_DIR_ENV_VARS; ++btCount)
   {
      if((pszEnvVarSetting = (char *)getenv(apszEnvVarNames[btCount])) != NULL)
      {
         if((nResult = ODSearchInDir(papszFileNames, nNumFileNames, ppszFound,
            pszEnvVarSetting)) != -1)
         {
            return(nResult);
         }
      }
   }

   return(-1);
}


/* Allocate a candidate, or copy an exact filename with directory "".
 * A failed allocation must never redirect discovery to another caller. */
char *ODBuildDropPath(const char *directory, const char *name)
{
   size_t d = strlen(directory), n = strlen(name);
   char *path = NULL;
   if(d <= INT_MAX - 2 && n <= INT_MAX - 2 - d)
      path = (char *)malloc(d + n + 2);
   if(!path)
   {
      ODInitError("Unable to allocate drop file path.");
      exit(od_control.od_errorlevel[1]);
   }
   ODMakeFilename(path, directory, name, (INT)(d + n + 2));
   return path;
}


/* ----------------------------------------------------------------------------
 * ODSearchInDir()                                     *** PRIVATE FUNCTION ***
 *
 * Private helper function used by ODSearchForDropFile(). Searches for a drop
 * file in a single specified directory. The heuristic for selecting a drop
 * file, if more than one exists, is described in the header for the
 * ODSearchForDropFile() function.
 *
 * Parameters: papszFileNames - Array of possible drop file names.
 *
 *             nNumFilesNames - The number of names in papszFileNames.
 *
 *             ppszFound      - Receives an allocated path on success.
 *                              The caller releases it with free().
 *
 *             pszDirectory   - Name of the directory to search in.
 *
 *     Return: Index in the array of the file that was found, or -1 if no
 *             potential drop file was found.
 */
static INT ODSearchInDir(char **papszFileNames, INT nNumFileNames,
   char **ppszFound, char *pszDirectory)
{
   BYTE btCount;
   char *szFullName, *selected = NULL;
   INT nFound = -1;
   tODDirHandle hDir;
   tODDirEntry DirEntry;
   time_t LatestTime = 0;

   ASSERT(papszFileNames != NULL);
   ASSERT(nNumFileNames > 0);
   ASSERT(ppszFound != NULL);
   ASSERT(pszDirectory != NULL);

   for(btCount=0; btCount < nNumFileNames; ++btCount)
   {
      /* Do not consider DORINFO1.DEF if a DORINFOx.DEF for this node has */
      /* been found. */
      if(btCount == 2 && nFound == 1)
      {
         continue;
      }

      ASSERT(papszFileNames[btCount] != NULL);

      szFullName = ODBuildDropPath(pszDirectory, papszFileNames[btCount]);

#ifdef ODPLAT_NIX
      /* The DOS names of EXITINFO and DORINFO are case insensitive. */
      if(btCount <= 2 && !ODExitCompanion(szFullName,papszFileNames[btCount]))
      {
         free(szFullName);
         continue;
      }
#endif
      /* Attempt to open directory. */
      if(ODDirOpen(szFullName, DIR_ATTRIB_NORMAL | DIR_ATTRIB_ARCH, &hDir)
         == kODRCSuccess)
      {
         /* Read the first matching entry in the directory. */
         ODDirRead(hDir, &DirEntry);

         if(nFound == -1
            || DirEntry.LastWriteTime > LatestTime + DROPFILE_TIME_LEEWAY)
         {
            if(!ODFileAccessMode(szFullName, 4))
            {
               free(selected);
               selected = szFullName;
               szFullName = NULL;
               nFound=btCount;
               LatestTime = DirEntry.LastWriteTime;
            }
         }

         /* Close the open directory. */
         ODDirClose(hDir);
      }
      free(szFullName);
   }

   if(nFound != -1)
      *ppszFound = selected;

   return(nFound);
}


#define OD_EXITINFO_FROM_LE16(field) do { \
   const BYTE *pODBytes = (const BYTE *)&(field); \
   (field) = (WORD)((WORD)pODBytes[0] | ((WORD)pODBytes[1] << 8)); \
} while(0)

#define OD_EXITINFO_FROM_LE32(field) do { \
   const BYTE *pODBytes = (const BYTE *)&(field); \
   (field) = (DWORD)((DWORD)pODBytes[0] | ((DWORD)pODBytes[1] << 8) \
      | ((DWORD)pODBytes[2] << 16) | ((DWORD)pODBytes[3] << 24)); \
} while(0)

#define OD_EXITINFO_TO_LE16(field) do { \
   WORD wODValue = (WORD)(field); \
   BYTE *pODBytes = (BYTE *)&(field); \
   pODBytes[0] = (BYTE)wODValue; \
   pODBytes[1] = (BYTE)(wODValue >> 8); \
} while(0)

#define OD_EXITINFO_TO_LE32(field) do { \
   DWORD dwODValue = (DWORD)(field); \
   BYTE *pODBytes = (BYTE *)&(field); \
   pODBytes[0] = (BYTE)dwODValue; \
   pODBytes[1] = (BYTE)(dwODValue >> 8); \
   pODBytes[2] = (BYTE)(dwODValue >> 16); \
   pODBytes[3] = (BYTE)(dwODValue >> 24); \
} while(0)


/* ----------------------------------------------------------------------------
 * ODExitInfoPrimitiveEndian()
 *
 * Converts every multi-byte field in a byte-packed pre-RA2 EXITINFO.BBS
 * record between its little-endian disk representation and host values.
 */
void ODExitInfoPrimitiveEndian(tExitInfoRecord *pRecord,
   BOOL bFromLittleEndian)
{
   unsigned nIndex;

   if(bFromLittleEndian)
   {
      OD_EXITINFO_FROM_LE16(pRecord->baud);
      OD_EXITINFO_FROM_LE32(pRecord->num_calls);
      for(nIndex = 0; nIndex < 24; ++nIndex)
         OD_EXITINFO_FROM_LE16(pRecord->busyperhour[nIndex]);
      for(nIndex = 0; nIndex < 7; ++nIndex)
         OD_EXITINFO_FROM_LE16(pRecord->busyperday[nIndex]);
      OD_EXITINFO_FROM_LE16(pRecord->credit);
      OD_EXITINFO_FROM_LE16(pRecord->pending);
      OD_EXITINFO_FROM_LE16(pRecord->posted);
      OD_EXITINFO_FROM_LE16(pRecord->lastread);
      OD_EXITINFO_FROM_LE16(pRecord->sec);
      OD_EXITINFO_FROM_LE16(pRecord->nocalls);
      OD_EXITINFO_FROM_LE16(pRecord->ups);
      OD_EXITINFO_FROM_LE16(pRecord->downs);
      OD_EXITINFO_FROM_LE16(pRecord->upk);
      OD_EXITINFO_FROM_LE16(pRecord->downk);
      OD_EXITINFO_FROM_LE16(pRecord->todayk);
      OD_EXITINFO_FROM_LE16(pRecord->elapsed);
      OD_EXITINFO_FROM_LE16(pRecord->screenlen);
      OD_EXITINFO_FROM_LE16(pRecord->xirecord);
      OD_EXITINFO_FROM_LE16(pRecord->timelimit);
      OD_EXITINFO_FROM_LE32(pRecord->loginsec);
      OD_EXITINFO_FROM_LE32(pRecord->net_credit);
      OD_EXITINFO_FROM_LE16(pRecord->userrecord);
      OD_EXITINFO_FROM_LE16(pRecord->readthru);
      OD_EXITINFO_FROM_LE16(pRecord->numberpages);
      OD_EXITINFO_FROM_LE16(pRecord->downloadlimint);
      OD_EXITINFO_FROM_LE16(pRecord->bbs.qbbs.screenlength);
   }
   else
   {
      OD_EXITINFO_TO_LE16(pRecord->baud);
      OD_EXITINFO_TO_LE32(pRecord->num_calls);
      for(nIndex = 0; nIndex < 24; ++nIndex)
         OD_EXITINFO_TO_LE16(pRecord->busyperhour[nIndex]);
      for(nIndex = 0; nIndex < 7; ++nIndex)
         OD_EXITINFO_TO_LE16(pRecord->busyperday[nIndex]);
      OD_EXITINFO_TO_LE16(pRecord->credit);
      OD_EXITINFO_TO_LE16(pRecord->pending);
      OD_EXITINFO_TO_LE16(pRecord->posted);
      OD_EXITINFO_TO_LE16(pRecord->lastread);
      OD_EXITINFO_TO_LE16(pRecord->sec);
      OD_EXITINFO_TO_LE16(pRecord->nocalls);
      OD_EXITINFO_TO_LE16(pRecord->ups);
      OD_EXITINFO_TO_LE16(pRecord->downs);
      OD_EXITINFO_TO_LE16(pRecord->upk);
      OD_EXITINFO_TO_LE16(pRecord->downk);
      OD_EXITINFO_TO_LE16(pRecord->todayk);
      OD_EXITINFO_TO_LE16(pRecord->elapsed);
      OD_EXITINFO_TO_LE16(pRecord->screenlen);
      OD_EXITINFO_TO_LE16(pRecord->xirecord);
      OD_EXITINFO_TO_LE16(pRecord->timelimit);
      OD_EXITINFO_TO_LE32(pRecord->loginsec);
      OD_EXITINFO_TO_LE32(pRecord->net_credit);
      OD_EXITINFO_TO_LE16(pRecord->userrecord);
      OD_EXITINFO_TO_LE16(pRecord->readthru);
      OD_EXITINFO_TO_LE16(pRecord->numberpages);
      OD_EXITINFO_TO_LE16(pRecord->downloadlimint);
      OD_EXITINFO_TO_LE16(pRecord->bbs.qbbs.screenlength);
   }
}


/* ----------------------------------------------------------------------------
 * ODExitInfoExtendedEndian()
 *
 * Converts the multi-byte field in a byte-packed RemoteAccess 1.x extension.
 */
void ODExitInfoExtendedEndian(tExtendedExitInfo *pRecord,
   BOOL bFromLittleEndian)
{
   if(bFromLittleEndian)
      OD_EXITINFO_FROM_LE16(pRecord->deducted_time);
   else
      OD_EXITINFO_TO_LE16(pRecord->deducted_time);
}


/* ----------------------------------------------------------------------------
 * ODExitInfoRA2Endian()
 *
 * Converts every multi-byte field in a byte-packed RemoteAccess 2.x record.
 */
void ODExitInfoRA2Endian(tRA2ExitInfoRecord *pRecord,
   BOOL bFromLittleEndian)
{
   unsigned nIndex;

   if(bFromLittleEndian)
   {
      OD_EXITINFO_FROM_LE16(pRecord->baud);
      OD_EXITINFO_FROM_LE32(pRecord->num_calls);
      for(nIndex = 0; nIndex < 24; ++nIndex)
         OD_EXITINFO_FROM_LE16(pRecord->busyperhour[nIndex]);
      for(nIndex = 0; nIndex < 7; ++nIndex)
         OD_EXITINFO_FROM_LE16(pRecord->busyperday[nIndex]);
      OD_EXITINFO_FROM_LE32(pRecord->password_crc);
      OD_EXITINFO_FROM_LE32(pRecord->credit);
      OD_EXITINFO_FROM_LE32(pRecord->pending);
      OD_EXITINFO_FROM_LE16(pRecord->posted);
      OD_EXITINFO_FROM_LE16(pRecord->sec);
      OD_EXITINFO_FROM_LE32(pRecord->lastread);
      OD_EXITINFO_FROM_LE32(pRecord->nocalls);
      OD_EXITINFO_FROM_LE32(pRecord->ups);
      OD_EXITINFO_FROM_LE32(pRecord->downs);
      OD_EXITINFO_FROM_LE32(pRecord->upk);
      OD_EXITINFO_FROM_LE32(pRecord->downk);
      OD_EXITINFO_FROM_LE32(pRecord->todayk);
      OD_EXITINFO_FROM_LE16(pRecord->elapsed);
      OD_EXITINFO_FROM_LE16(pRecord->screenlen);
      OD_EXITINFO_FROM_LE16(pRecord->group);
      for(nIndex = 0; nIndex < 200; ++nIndex)
         OD_EXITINFO_FROM_LE16(pRecord->combinedrecord[nIndex]);
      OD_EXITINFO_FROM_LE16(pRecord->msgarea);
      OD_EXITINFO_FROM_LE16(pRecord->filearea);
      OD_EXITINFO_FROM_LE16(pRecord->file_group);
      OD_EXITINFO_FROM_LE32(pRecord->xirecord);
      OD_EXITINFO_FROM_LE16(pRecord->msg_group);
      OD_EXITINFO_FROM_LE16(pRecord->timelimit);
      OD_EXITINFO_FROM_LE32(pRecord->loginsec);
      OD_EXITINFO_FROM_LE16(pRecord->userrecord);
      OD_EXITINFO_FROM_LE16(pRecord->readthru);
      OD_EXITINFO_FROM_LE16(pRecord->numberpages);
      OD_EXITINFO_FROM_LE16(pRecord->downloadlimit);
      OD_EXITINFO_FROM_LE32(pRecord->logonpasswordcrc);
      OD_EXITINFO_FROM_LE16(pRecord->deducted_time);
      OD_EXITINFO_FROM_LE16(pRecord->menu_cost_per_min);
   }
   else
   {
      OD_EXITINFO_TO_LE16(pRecord->baud);
      OD_EXITINFO_TO_LE32(pRecord->num_calls);
      for(nIndex = 0; nIndex < 24; ++nIndex)
         OD_EXITINFO_TO_LE16(pRecord->busyperhour[nIndex]);
      for(nIndex = 0; nIndex < 7; ++nIndex)
         OD_EXITINFO_TO_LE16(pRecord->busyperday[nIndex]);
      OD_EXITINFO_TO_LE32(pRecord->password_crc);
      OD_EXITINFO_TO_LE32(pRecord->credit);
      OD_EXITINFO_TO_LE32(pRecord->pending);
      OD_EXITINFO_TO_LE16(pRecord->posted);
      OD_EXITINFO_TO_LE16(pRecord->sec);
      OD_EXITINFO_TO_LE32(pRecord->lastread);
      OD_EXITINFO_TO_LE32(pRecord->nocalls);
      OD_EXITINFO_TO_LE32(pRecord->ups);
      OD_EXITINFO_TO_LE32(pRecord->downs);
      OD_EXITINFO_TO_LE32(pRecord->upk);
      OD_EXITINFO_TO_LE32(pRecord->downk);
      OD_EXITINFO_TO_LE32(pRecord->todayk);
      OD_EXITINFO_TO_LE16(pRecord->elapsed);
      OD_EXITINFO_TO_LE16(pRecord->screenlen);
      OD_EXITINFO_TO_LE16(pRecord->group);
      for(nIndex = 0; nIndex < 200; ++nIndex)
         OD_EXITINFO_TO_LE16(pRecord->combinedrecord[nIndex]);
      OD_EXITINFO_TO_LE16(pRecord->msgarea);
      OD_EXITINFO_TO_LE16(pRecord->filearea);
      OD_EXITINFO_TO_LE16(pRecord->file_group);
      OD_EXITINFO_TO_LE32(pRecord->xirecord);
      OD_EXITINFO_TO_LE16(pRecord->msg_group);
      OD_EXITINFO_TO_LE16(pRecord->timelimit);
      OD_EXITINFO_TO_LE32(pRecord->loginsec);
      OD_EXITINFO_TO_LE16(pRecord->userrecord);
      OD_EXITINFO_TO_LE16(pRecord->readthru);
      OD_EXITINFO_TO_LE16(pRecord->numberpages);
      OD_EXITINFO_TO_LE16(pRecord->downloadlimit);
      OD_EXITINFO_TO_LE32(pRecord->logonpasswordcrc);
      OD_EXITINFO_TO_LE16(pRecord->deducted_time);
      OD_EXITINFO_TO_LE16(pRecord->menu_cost_per_min);
   }
}


/* ----------------------------------------------------------------------------
 * ODReadExitInfoPrimitive()
 *
 * Reads the core a of pre-RA2 style EXITINFO.BBS file.
 *
 * Parameters: pfDropFile - Pointer to already open EXITINFO.BBS file.
 *
 *             nCount     - Specifies the number of bytes to read.
 *
 *     Return: TRUE on success, or FALSE on failure.
 */
BOOL ODReadExitInfoPrimitive(FILE *pfDropFile, INT nCount)
{
   if((pExitInfoRecord=calloc(1, sizeof(tExitInfoRecord)))==NULL) return(FALSE);

   if(fread(pExitInfoRecord,1,nCount,pfDropFile)!=(size_t)nCount)
   {
      free(pExitInfoRecord);
      pExitInfoRecord = NULL;
      return(FALSE);
   }

   ODExitInfoPrimitiveEndian(pExitInfoRecord, TRUE);

                                          /* now we read all the data from the */
                                          /* EXITINFO structure to the OpenDoors */
                                          /* control structure. This may look */
                                          /* a bit messy, but it gets the job */
                                          /* done, and allows the programmer */
                                          /* to access all the strings in C */
                                          /* format instead of Pascal */
   od_control.baud=pExitInfoRecord->baud;
   od_control.system_calls=pExitInfoRecord->num_calls;
   ODStringPascalToC(od_control.system_last_caller,pExitInfoRecord->last_caller,35);
   ODStringPascalToC(od_control.timelog_start_date,pExitInfoRecord->start_date,8);
   memcpy(od_control.timelog_busyperhour, pExitInfoRecord->busyperhour,
      sizeof(od_control.timelog_busyperhour));
   memcpy(od_control.timelog_busyperday, pExitInfoRecord->busyperday,
      sizeof(od_control.timelog_busyperday));
   ODStringPascalToC(od_control.user_name,pExitInfoRecord->uname,35);
   ODStringPascalToC(od_control.user_location,pExitInfoRecord->uloc,25);
   ODStringPascalToC(od_control.user_password,pExitInfoRecord->password,15);
   ODStringPascalToC(od_control.user_dataphone,pExitInfoRecord->dataphone,12);
   ODStringPascalToC(od_control.user_homephone,pExitInfoRecord->homephone,12);
   ODStringPascalToC(od_control.user_lasttime,pExitInfoRecord->lasttime,5);
   ODStringPascalToC(od_control.user_lastdate,pExitInfoRecord->lastdate,8);
   memcpy(&od_control.user_attribute,&pExitInfoRecord->attrib,5);
   od_control.user_net_credit=pExitInfoRecord->credit;
   od_control.user_pending=pExitInfoRecord->pending;
   od_control.user_messages=pExitInfoRecord->posted;
   od_control.user_lastread=pExitInfoRecord->lastread;
   od_control.user_security=pExitInfoRecord->sec;
   od_control.user_numcalls=pExitInfoRecord->nocalls;
   od_control.user_uploads=pExitInfoRecord->ups;
   od_control.user_downloads=pExitInfoRecord->downs;
   od_control.user_upk=pExitInfoRecord->upk;
   od_control.user_downk=pExitInfoRecord->downk;
   od_control.user_todayk=pExitInfoRecord->todayk;
   memcpy(&od_control.user_time_used,&pExitInfoRecord->elapsed,6);
   od_control.user_group=pExitInfoRecord->group;
   od_control.user_xi_record=pExitInfoRecord->xirecord;
   od_control.event_status=pExitInfoRecord->status;
   ODStringPascalToC(od_control.event_starttime,pExitInfoRecord->starttime,5);
   memcpy(&od_control.event_errorlevel,&pExitInfoRecord->errorlevel,3);
   ODStringPascalToC(od_control.event_last_run,pExitInfoRecord->lasttimerun,8);
   memcpy(&od_control.user_netmailentered,&pExitInfoRecord->netmailentered,2);
   ODStringPascalToC(od_control.user_logintime,pExitInfoRecord->logintime,5);
   ODStringPascalToC(od_control.user_logindate,pExitInfoRecord->logindate,8);

   /* Note that the timelimit field is skipped here. This value has already */
   /* been read from the DORINFOx.DEF file, and is not consistently written */
   /* to the EXITINFO.BBS file by various BBS packages.                     */

   /* The later credit in the session record is distinct from UserInfo.Credit. */
   od_control.user_loginsec = (INT32)pExitInfoRecord->loginsec;
   od_control.user_account_credit = pExitInfoRecord->net_credit;
   od_control.user_num = pExitInfoRecord->userrecord;
   od_control.user_readthru = (INT16)pExitInfoRecord->readthru;
   od_control.user_numpages = (INT16)pExitInfoRecord->numberpages;
   od_control.user_downlimit = (INT16)pExitInfoRecord->downloadlimint;
   od_control.user_ansi=od_control.user_attribute&8;
   od_control.user_avatar=od_control.user_attrib2&2;

   return(TRUE);
}


/* ----------------------------------------------------------------------------
 * ODWriteExitInfoPrimitive()
 *
 * Writes the core a of pre-RA2 style EXITINFO.BBS file.
 *
 * Parameters: pfDropFile - Pointer to already open EXITINFO.BBS file.
 *
 *             nCount     - Number of bytes to be written.
 *
 *     Return: TRUE on success, or FALSE on failure.
 */
INT ODWriteExitInfoPrimitive(FILE *pfDropFile, INT nCount)
{
   tODControl *state = odWriteState ? odWriteState : &od_control;
   INT nToReturn;
   DWORD dwActiveMinutes;
   INT nUserTimeLost;
   INT nTimeSubtractedBySysop;
   time_t nCurrentUnixTime;

   pExitInfoRecord->num_calls=state->system_calls;
   ODStringCToPascal(pExitInfoRecord->last_caller,35,state->system_last_caller);
   ODStringCToPascal(pExitInfoRecord->start_date,8,state->timelog_start_date);
   memcpy(pExitInfoRecord->busyperhour, state->timelog_busyperhour,
      sizeof(pExitInfoRecord->busyperhour));
   memcpy(pExitInfoRecord->busyperday, state->timelog_busyperday,
      sizeof(pExitInfoRecord->busyperday));
   ODStringCToPascal(pExitInfoRecord->uname,35,state->user_name);
   ODStringCToPascal(pExitInfoRecord->uloc,25,state->user_location);
   ODStringCToPascal(pExitInfoRecord->password,15,state->user_password);
   ODStringCToPascal(pExitInfoRecord->dataphone,12,state->user_dataphone);
   ODStringCToPascal(pExitInfoRecord->homephone,12,state->user_homephone);
   ODStringCToPascal(pExitInfoRecord->lasttime,5,state->user_lasttime);
   ODStringCToPascal(pExitInfoRecord->lastdate,8,state->user_lastdate);
   memcpy(&pExitInfoRecord->attrib,&state->user_attribute,5);
   pExitInfoRecord->credit=(WORD)state->user_net_credit;
   pExitInfoRecord->pending=(WORD)state->user_pending;
   pExitInfoRecord->posted=(WORD)state->user_messages;
   pExitInfoRecord->lastread=(WORD)state->user_lastread;
   pExitInfoRecord->sec=(WORD)state->user_security;
   pExitInfoRecord->nocalls=(WORD)state->user_numcalls;
   pExitInfoRecord->ups=(WORD)state->user_uploads;
   pExitInfoRecord->downs=(WORD)state->user_downloads;
   pExitInfoRecord->upk=(WORD)state->user_upk;
   pExitInfoRecord->downk=(WORD)state->user_downk;
   pExitInfoRecord->todayk=(WORD)state->user_todayk;
   memcpy(&pExitInfoRecord->elapsed,&state->user_time_used,6);
   pExitInfoRecord->group = (BYTE)state->user_group;
   pExitInfoRecord->xirecord=(WORD)state->user_xi_record;
   pExitInfoRecord->status=state->event_status;
   pExitInfoRecord->status=state->event_status;
   ODStringCToPascal(pExitInfoRecord->starttime,5,state->event_starttime);
   memcpy(&pExitInfoRecord->errorlevel,&state->event_errorlevel,3);
   ODStringCToPascal(pExitInfoRecord->lasttimerun,8,state->event_last_run);
   memcpy(&pExitInfoRecord->netmailentered,&state->user_netmailentered,2);
   ODStringCToPascal(pExitInfoRecord->logintime,5,state->user_logintime);
   ODStringCToPascal(pExitInfoRecord->logindate,8,state->user_logindate);

   /* Calculate new time limit based on how time was adjusted during door's */
   /* execution.                                                            */
   nCurrentUnixTime = time(NULL);
   if(state != odHostControl && ODGetElapsedMinutes(&dwActiveMinutes, nStartupUnixTime,
      nCurrentUnixTime))
   {
      nUserTimeLost = (nInitialRemaining - state->user_timelimit);
      nTimeSubtractedBySysop = nUserTimeLost - (int)dwActiveMinutes;
      pExitInfoRecord->timelimit -= nTimeSubtractedBySysop;
   }

   pExitInfoRecord->loginsec = (DWORD)state->user_loginsec;
   pExitInfoRecord->net_credit = state->user_account_credit;
   pExitInfoRecord->userrecord = state->user_num;
   pExitInfoRecord->readthru = (WORD)state->user_readthru;
   pExitInfoRecord->numberpages = (WORD)state->user_numpages;
   pExitInfoRecord->downloadlimint = (WORD)state->user_downlimit;

   ODExitInfoPrimitiveEndian(pExitInfoRecord, FALSE);
   nToReturn=(fwrite(pExitInfoRecord,1,nCount,pfDropFile) == (size_t)nCount);
   ODExitInfoPrimitiveEndian(pExitInfoRecord, TRUE);
   return(nToReturn);
}


/* ----------------------------------------------------------------------------
 * ODAtExitCallback()
 *
 * OpenDoors sets up the C library to call back this function when the program
 * is about to exit. OpenDoors uses this function to attempt to trap the
 * condition where the programmer exits the program without explicitly calling
 * od_exit(). If the program is about to exit, and OpenDoors is still active,
 * then od_exit() is called.
 *
 * It is not recommended that the programmer using OpenDoors rely on this
 * mechanism, because:
 *
 *    1. It doesn't seem to be supported by all compilers.
 *
 *    2. It doesn't permit OpenDoors to determine the actual error level
 *       that the program is exiting with in order to report this information
 *       in the log file (if enabled).
 *
 * Parameters: none
 *
 *     Return: void
 */
#ifndef ODPLAT_WIN32
void ODAtExitCallback(void)
{
   if(bODInitialized)
   {
      bPreOrExit = TRUE;
      if(od_control.od_errorlevel[0])
      {
         od_exit(od_control.od_errorlevel[7],FALSE);
      }
      else
      {
         od_exit(6,FALSE);
      }
   }
}
#endif /* !ODPLAT_WIN32 */


/* Currently, these functions are only used in the Win32 version. */
#ifdef ODPLAT_WIN32


/* ----------------------------------------------------------------------------
 * ODSendModemCommand()                                *** PRIVATE FUNCTION ***
 *
 * Sends a sequence of commands to the modem, waiting for the specified
 * response between each command. The command sequence is retried the specified
 * number of times.
 *
 * Parameters: pszCommand - Command string to send to the modem, along with
 *                          response strings. Each of these are separated by
 *                          a space character. A pipe character ('|') denotes a
 *                          CR, and a tilde character ('~') denotes a one
 *                          second pause.
 *
 *             nRetries   - Number of times to retry command sequence.
 *
 *     Return: TRUE on success, or FALSE if some expected response string was
 *             not received from the modem after modem response timeout period.
 */
static BOOL ODSendModemCommand(char *pszCommand, int nRetries)
{
   ASSERT(pszCommand != NULL);
   ASSERT(nRetries >= 1);

   while(nRetries--)
   {
      if(ODSendModemCommandOnce(pszCommand))
      {
         return(TRUE);
      }
   }

   return(FALSE);
}


/* ----------------------------------------------------------------------------
 * ODSendModemCommandOnce()                            *** PRIVATE FUNCTION ***
 *
 * Sends a series of commands to the modem, waiting for the specified response
 * between each command.
 *
 * Parameters: pszCommand - Command string to send to the modem, along with
 *                          response strings. Each of these are separated by
 *                          a space character. A pipe character ('|') denotes a
 *                          CR, and a tilde character ('~') denotes a one
 *                          second pause.
 *
 *     Return: TRUE on success, or FALSE if some expected response string was
 *             not received from the modem after modem response timeout period.
 */
static BOOL ODSendModemCommandOnce(char *pszCommand)
{
   char *pchCurrent;
   char szResponse[MAX_RESPONSE_LEN + 1];
   int nResponsePos = 0;
   BOOL bSendingCommand = TRUE;

   ASSERT(pszCommand != NULL);

   /* We must be operating in remote mode. */
   ASSERT(od_control.baud != 0);

   /* Loop through each character in the string. */
   for(pchCurrent = pszCommand; *pchCurrent != '\0'; ++pchCurrent)
   {
      /* What we do with this character depends upon whether we are */
      /* currently sending a command, or waiting for a response.    */
      if(bSendingCommand)
      {
         switch(*pchCurrent)
         {
            case ' ':
               /* A space character denotes that we should toggle between */
               /* sending a command and receiving a response.             */
               bSendingCommand = FALSE;

               /* Start at the beginning of the empty response string. */
               nResponsePos = 0;
               szResponse[0] = '\0';
               break;

            case '|':
               /* A pipe character denotes that a carriage return should be */
               /* send to the modem.                                        */
               ODCoreSendRemoteByte('\r');
#ifdef OD_DIAGNOSTICS
               strcat(szDebugWorkString, "\n");
#endif /* OD_DIAGNOSTICS */
               break;

            case '~':
               /* A tilde character denotes a 1 second pause. */
               ODAPISleep(1000);
               break;

            default:
               /* Otherwise, send this character as is. */
               ODCoreSendRemoteByte((BYTE)*pchCurrent);
#ifdef OD_DIAGNOSTICS
               {
                  char szAppend[2];
                  szAppend[0] = *pchCurrent;
                  szAppend[1] = 0;
                  strcat(szDebugWorkString, szAppend);
               }
#endif /* OD_DIAGNOSTICS */
         }

         ODAPISleep(200);
      }
      else
      {
         /* We are currently building a string that we should wait for. */
         switch(*pchCurrent)
         {
            case ' ':
               /* A space character denotes that we should toggle between */
               /* sending a command and receiving a response.             */

               /* Wait until the response string we have built is received. */
               if(!ODWaitForString(szResponse, RESPONSE_TIMEOUT))
               {
                  /* If string was not received, then return now. */
                  return(FALSE);
               }

               /* Switch to sending command mode. */
               bSendingCommand = TRUE;
               break;

            case '~':
               /* Pauses are ignored in response strings. */
               break;

            default:
               /* Otherwise, add this character to the response string. */
               if(nResponsePos < MAX_RESPONSE_LEN)
               {
                  szResponse[nResponsePos] = *pchCurrent;
                  ++nResponsePos;
                  szResponse[nResponsePos] = '\0';
               }
         }
      }
   }

   /* Return with success. */
   return(TRUE);
}


/* ----------------------------------------------------------------------------
 * ODWaitForString()                                   *** PRIVATE FUNCTION ***
 *
 * Waits for the specified string to be received from the modem, for up to
 * the specified length of time.
 *
 * Parameters: pszResponse     - Pointer to the string to wait for.
 *
 *             ResponseTimeout - The maximum time, in milliseconds, to wait.
 *
 *     Return: TRUE on success, or FALSE if some expected response string was
 *             not received from the modem after modem response timeout period.
 */
static BOOL ODWaitForString(char *pszResponse, tODMilliSec ResponseTimeout)
{
   tODTimer Timer;
   char szReceived[MAX_RESPONSE_LEN + 1] = "\0";
   tODInputEvent InputEvent;
   tODResult Result;
#ifdef OD_THREAD_SUPPORT
   tODMilliSec Slice;
   unsigned nSavedAPILevel;
#endif

   ASSERT(pszResponse != NULL);
   ASSERT(ResponseTimeout > 0);

   /* We must be operating in remote mode. */
   ASSERT(od_control.baud != 0);

   /* If response string is empty, then we don't wait for anything. */
   if(strlen(pszResponse) == 0) return(TRUE);

#ifdef OD_DIAGNOSTICS
   strcat(szDebugWorkString, "[");
#endif /* OD_DIAGNOSTICS */

   ODTimerStart(&Timer, ResponseTimeout);
   while(!ODTimerElapsed(&Timer))
   {
#ifdef OD_THREAD_SUPPORT
      Slice = ODTimerLeft(&Timer);
      if(Slice > 50) Slice = 50;
      nSavedAPILevel = ODSyncAPIRelease();
      Result = ODInQueueGetNextEvent(hODInputQueue, &InputEvent,
         Slice);
      ODSyncAPIReacquire(nSavedAPILevel);
#else
      Result = ODInQueueGetNextEvent(hODInputQueue, &InputEvent,
         ODTimerLeft(&Timer));
#endif
      if(Result == kODRCSuccess)
      {
         if(InputEvent.bFromRemote && InputEvent.EventType == EVENT_CHARACTER)
         {
#ifdef OD_DIAGNOSTICS
            {
               char szAppend[2];
               szAppend[0] = InputEvent.chKeyPress;
               szAppend[1] = 0;
               strcat(szDebugWorkString, szAppend);
            }
#endif /* OD_DIAGNOSTICS */

            /* Add the received character to the received string. */
            if(strlen(szReceived) == MAX_RESPONSE_LEN)
            {
               memmove(szReceived, szReceived + 1, MAX_RESPONSE_LEN);
            }
            szReceived[strlen(szReceived) + 1] = '\0';
            szReceived[strlen(szReceived)] = InputEvent.chKeyPress;

            /* If the sequence has been received, then return with success. */
            if(strstr(szReceived, pszResponse) != NULL)
            {
#ifdef OD_DIAGNOSTICS
               strcat(szDebugWorkString, "]");
#endif /* OD_DIAGNOSTICS */
               return(TRUE);
            }
         }
      }
      else
      {
         /* Poll communications and timers between bounded waits. */
#ifdef OD_THREAD_SUPPORT
         if(!ODSyncAPICheckpoint()) return(FALSE);
#else
         ODAPISleep(0);
#endif
      }
   }

#ifdef OD_DIAGNOSTICS
   strcat(szDebugWorkString, "]");
#endif /* OD_DIAGNOSTICS */

   /* Indicate that string was not received in the time alotted. */
   return(FALSE);
}


/* ----------------------------------------------------------------------------
 * ODAPISleep()                                       *** PRIVATE FUNCTION ***
 *
 * Sleeps from inside an API operation while allowing
 * cooperative kernel work to progress.
 */
static void ODAPISleep(tODMilliSec Milliseconds)
{
#ifdef OD_THREAD_SUPPORT
   unsigned nSavedAPILevel = ODSyncAPIRelease();
   ODThreadSleep(Milliseconds);
   ODSyncAPIReacquire(nSavedAPILevel);
   ODSyncAPICheckpoint();
#else
   od_sleep(Milliseconds);
#endif
}


#if defined(OD_DIAGNOSTICS) && defined(ODPLAT_WIN32)
static void ODDiagnosticMessage(const char *pszText, const char *pszTitle)
{
#ifdef OD_THREAD_SUPPORT
   unsigned nSavedAPILevel = 0;

   if(ODSyncAPILevelActive())
      nSavedAPILevel = ODSyncAPIRelease();
#endif

   MessageBox(NULL, pszText, pszTitle, MB_OK);

#ifdef OD_THREAD_SUPPORT
   if(nSavedAPILevel != 0)
      ODSyncAPIReacquire(nSavedAPILevel);
#endif
}
#endif


/* ----------------------------------------------------------------------------
 * ODInExDisableDTR()
 *
 * Disables DTR response by the modem, if required.
 *
 * Parameters: None
 *
 *     Return: void
 */
void ODInExDisableDTR(void)
{
   BOOL bCarrier;

   /* If we are using the Door32 interface, then do not disable DTR. */
   if(od_control.od_com_method == COM_DOOR32 || od_control.od_com_method == COM_SOCKET)
   {
      return;
   }

   /* Check that carrier detect signal is still present. */
   ODComCarrier(hSerialPort, &bCarrier);
   if(bCarrier)
   {
      /* Only disable DTR response if OpenDoors opened the serial port, */
      /* and DTR disabling has not been explicitly turned off.          */
      if(od_control.od_open_handle == 0
         && !(od_control.od_disable & DIS_DTR_DISABLE))
      {
         if(!ODSendModemCommand(od_control.od_disable_dtr, 2))
         {
#ifdef OD_DIAGNOSTICS
            if(od_control.od_internal_debug)
            {
               ODDiagnosticMessage(szDebugWorkString, "DTR Disable FAILED!");
               szDebugWorkString[0] = '\0';
            }
#endif /* OD_DIAGNOSTICS */
         }
         else
         {
#ifdef OD_DIAGNOSTICS
            if(od_control.od_internal_debug)
            {
               ODDiagnosticMessage(szDebugWorkString,
                  "DTR Disable Succeeded!");
               szDebugWorkString[0] = '\0';
            }
#endif /* OD_DIAGNOSTICS */
         }
      }
   }
}

#endif /* ODPLAT_WIN32 */
