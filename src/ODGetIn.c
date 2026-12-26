/* OpenDoors Online Software Programming Toolkit
 * (C) Copyright 1991 - 1999 by Brian Pirie.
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
 *        File: ODGetIn.c
 *
 * Description: Implements the od_get_input() function, which obtains the
 *              next input event of any type, optionally performing
 *              translation.
 *
 *   Revisions: Date          Ver   Who  Change
 *              ---------------------------------------------------------------
 *              Jan 04, 1996  6.00  BP   Created.
 *              Jan 30, 1996  6.00  BP   Tweaked TREAT_ESC_AS_ANSI_TIMEOUT.
 *              Jan 30, 1996  6.00  BP   Replaced od_yield() with od_sleep().
 *              Jan 30, 1996  6.00  BP   Add ODInQueueGetNextEvent() timeout.
 *              Jan 31, 1996  6.00  BP   Added timeout for od_get_input().
 *              Feb 13, 1996  6.00  BP   Added od_get_input() flags parameter.
 *              Feb 19, 1996  6.00  BP   Changed version number to 6.00.
 *              Feb 19, 1996  6.00  BP   Switched to table implementation.
 *              Feb 25, 1996  6.00  BP   Added new control sequences to table.
 *              Feb 27, 1996  6.00  BP   Added od_max_key_latency.
 *              Mar 03, 1996  6.10  BP   Begin version 6.10.
 *              Aug 10, 2003  6.23  SH   *nix support
 *              Apr 11, 2005  6.23  SH   Fix hang forver on ESC press and latency timeout.
 */

#define BUILDING_OPENDOORS

#include <stddef.h>
#include <string.h>

#include "OpenDoor.h"
#include "ODInQue.h"
#include "ODCP437.h"
#include "ODCore.h"
#include "ODKrnl.h"

/* Control sequence table definitions. */
typedef struct
{
   char *pszSequence;
   char chExtendedKey;
   BOOL bIsControlKey;
} tODKeySequence;

tODKeySequence aKeySequences[] =
{
   /* VT-52 control sequences. */
   {"\033A", OD_KEY_UP, FALSE},
   {"\033B", OD_KEY_DOWN, FALSE},
   {"\033C", OD_KEY_RIGHT, FALSE},
   {"\033D", OD_KEY_LEFT, FALSE},
   {"\033H", OD_KEY_HOME, FALSE},
   {"\033K", OD_KEY_END, FALSE},
   {"\033P", OD_KEY_F1, FALSE},
   {"\033Q", OD_KEY_F2, FALSE},
   {"\033?w", OD_KEY_F3, FALSE},
   {"\033?x", OD_KEY_F4, FALSE},
   {"\033?t", OD_KEY_F5, FALSE},
   {"\033?u", OD_KEY_F6, FALSE},
   {"\033?q", OD_KEY_F7, FALSE},
   {"\033?r", OD_KEY_F8, FALSE},
   {"\033?p", OD_KEY_F9, FALSE},

   /* Control sequences common to VT-100/VT-102/VT-220/VT-320/ANSI. */
   {"\033[A", OD_KEY_UP, FALSE},
   {"\033[B", OD_KEY_DOWN, FALSE},
   {"\033[C", OD_KEY_RIGHT, FALSE},
   {"\033[D", OD_KEY_LEFT, FALSE},
   {"\033[M", OD_KEY_PGUP, FALSE},
   {"\033[H\x1b[2J", OD_KEY_PGDN, FALSE},
   {"\033[H", OD_KEY_HOME, FALSE},
   {"\033[K", OD_KEY_END, FALSE},
   {"\033[F", OD_KEY_END, FALSE},
   {"\033OP", OD_KEY_F1, FALSE},
   {"\033OQ", OD_KEY_F2, FALSE},
   {"\033OR", OD_KEY_F3, FALSE},
   {"\033OS", OD_KEY_F4, FALSE},

   /* VT-220/VT-320 specific control sequences. */
   {"\033[1~",  OD_KEY_HOME, FALSE}, /* Windows XP telnet.exe.  Is actually FIND */
   {"\033[2~",  OD_KEY_INSERT, FALSE},
   {"\033[3~",  OD_KEY_DELETE, FALSE},
   {"\033[4~",  OD_KEY_END, FALSE},  /* Windows XP telnet.exe.  Is actually SELECT */
   {"\033[5~",  OD_KEY_PGUP, FALSE},
   {"\033[6~",  OD_KEY_PGDN, FALSE},
   {"\033[17~", OD_KEY_F6, FALSE},
   {"\033[18~", OD_KEY_F7, FALSE},
   {"\033[19~", OD_KEY_F8, FALSE},
   {"\033[20~", OD_KEY_F9, FALSE},
   {"\033[21~", OD_KEY_F10, FALSE},
   {"\033[23~", OD_KEY_F11, FALSE},
   {"\033[24~", OD_KEY_F12, FALSE},

   /* XTerm specific control sequences */
   {"\033[15~", OD_KEY_F5, FALSE},

   /* Old, deprecated XTerm specific control sequences */
   {"\033[11~", OD_KEY_F1, FALSE},
   {"\033[12~", OD_KEY_F2, FALSE},
   {"\033[13~", OD_KEY_F3, FALSE},
   {"\033[14~", OD_KEY_F4, FALSE},

   /* ANSI-specific control sequences. */
   {"\033[L", OD_KEY_HOME, FALSE},
   {"\033Ow", OD_KEY_F3, FALSE},
   {"\033Ox", OD_KEY_F4, FALSE},
   {"\033Ot", OD_KEY_F5, FALSE},
   {"\033Ou", OD_KEY_F6, FALSE},
   {"\033Oq", OD_KEY_F7, FALSE},
   {"\033Or", OD_KEY_F8, FALSE},
   {"\033Op", OD_KEY_F9, FALSE},

   /* ECMA-48-specific control sequences. */
   {"\033[V", OD_KEY_PGUP, FALSE},
   {"\033[U", OD_KEY_PGDN, FALSE},

   /* PROCOMM-specific control sequences (non-keypad alternatives). */
   {"\033OA", OD_KEY_UP, FALSE},
   {"\033OB", OD_KEY_DOWN, FALSE},
   {"\033OC", OD_KEY_RIGHT, FALSE},
   {"\033OD", OD_KEY_LEFT, FALSE},
   {"\033OH", OD_KEY_HOME, FALSE},
   {"\033OK", OD_KEY_END, FALSE},
   {"\033OF", OD_KEY_END, FALSE},

   /* Other standard control sequences. */
   {"\x16\t", OD_KEY_INSERT, TRUE},

   /* OpenDoors-specific alternatives. */
   {"\x7f", OD_KEY_DELETE, FALSE},
   {"\x5", OD_KEY_UP, TRUE},
   {"\x18", OD_KEY_DOWN, TRUE},
   {"\x13", OD_KEY_LEFT, TRUE},
   {"\x4", OD_KEY_RIGHT, TRUE},
   {"\x7", OD_KEY_DELETE, TRUE},
   {"\x16", OD_KEY_INSERT, TRUE},
};

/* Constant that indicates no match has been found. */
#define NO_MATCH DIM(aKeySequences)

/* Configurable constants. */

/* The time, in milliseconds, to wait for a second character in a control */
/* sequence, before deciding that none is going to come.                  */
#define MAX_CHARACTER_LATENCY 250

/* Size of inbound sequence buffer. */
#define SEQUENCE_BUFFER_SIZE 10
#define OD_INCREMENTAL 0x8000U
static tODInputDeadline sequenceTimes[SEQUENCE_BUFFER_SIZE];
static tODInputDeadline utf8Times[4], doorwayTime;
static BOOL doorwayRemote;
/* A late continuation belongs to the next event, even for a raw read. */
static BOOL deferred;
static tODInputEvent deferredEvent;
static tODInputDeadline deferredTime;

/* Current control sequence received state. */
static char szCurrentSequence[SEQUENCE_BUFFER_SIZE] = "";
#if 0 /* Unused. */
static tODTimer SequenceFailTimer;
static BOOL bSequenceFromRemote;
static int nMatchedSequence = NO_MATCH;
static BOOL bTimerActive = FALSE;
#endif
static BOOL bDoorwaySequence = FALSE;
static enum
{
   kNoDoorwayPrefix,
   kLocalDoorwayPrefix,
   kRemoteDoorwayPrefix
} ePendingDoorwayPrefix = kNoDoorwayPrefix;

static BOOL bInputUTF8;
/* An adapter may have consumed a complete extra input event while
 * decoding the previous one. Never delay EOF for an incomplete prefix. */
static BOOL bindingPending;
ODAPIDEF void ODCALL od_set_input_pending(BOOL pending)
{
   bindingPending = pending;
}

static BYTE abUTF8[4];
static unsigned nUTF8;
static BOOL abPromptCR[2];

ODAPIDEF void ODCALL od_set_input_utf8(BOOL enabled)
{
   bInputUTF8 = enabled;
}

BOOL ODGetInputBuffered(void)
{
   return szCurrentSequence[0] || bDoorwaySequence
      || ePendingDoorwayPrefix != kNoDoorwayPrefix || deferred;
}

#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
/* Drain the queue, sequence decoder and any binding replay before EOF. */
BOOL ODInputPending(void)
{
   return ODInQueueWaiting(hODInputQueue) || ODGetInputBuffered() || bindingPending;
}
#endif

#ifdef ODPLAT_NIX
BOOL ODInputExhausted(void)
{
   return ODStdioEOF() && !ODInputPending();
}
#endif

/* Local private function prototypes. */
static int ODGetCodeIfLongest(WORD wFlags);
static int ODHaveStartOfSequence(WORD wFlags);
static int ODLongestFullCode(WORD wFlags);
static void ODShiftSeq(int chars);
static tODResult ODGetInputWait(tODInputEvent *pEvent,
   tODMilliSec TimeToWait);
static tODMilliSec ODGetInputDeadlineSlice(
   const tODInputDeadline *pDeadline);
static tODResult ODGetInputWaitUntil(tODInputEvent *pEvent,
   const tODInputDeadline *pDeadline, tODMilliSec MaxWait);
static BOOL ODGetInputCore(tODInputEvent *pInputEvent,
   tODMilliSec TimeToWait, WORD wFlags,
   const tODInputDeadline *pDeadline, BOOL literal);

/* Drop lookahead that has already left the common input queue. */
void ODGetInputReset(void)
{
   deferred = FALSE;
   nUTF8 = 0;
   abPromptCR[0] = abPromptCR[1] = FALSE;
   szCurrentSequence[0] = '\0';
   bDoorwaySequence = FALSE;
   ePendingDoorwayPrefix = kNoDoorwayPrefix;
}

static tODResult ODGetInputWait(tODInputEvent *pEvent,
   tODMilliSec TimeToWait)
{
   tODTimer Timer;
   tODMilliSec Slice;
   tODResult Result;
#ifdef OD_THREAD_SUPPORT
   unsigned nSavedAPILevel;
#endif

   if(TimeToWait != OD_NO_TIMEOUT)
      ODTimerStart(&Timer, TimeToWait);

   for(;;)
   {
      if(TimeToWait == 0)
         Slice = 0;
      else if(TimeToWait == OD_NO_TIMEOUT)
         Slice = 50;
      else
      {
         Slice = ODTimerLeft(&Timer);
         if(Slice == 0) return(kODRCTimeout);
         if(Slice > 50) Slice = 50;
      }

#ifdef OD_THREAD_SUPPORT
      if(Slice != 0) nSavedAPILevel = ODSyncAPIRelease();
#endif
      Result = ODInQueueGetNextEvent(hODInputQueue, pEvent, Slice);
#ifdef OD_THREAD_SUPPORT
      if(Slice != 0) ODSyncAPIReacquire(nSavedAPILevel);
#endif
      if(Result == kODRCSuccess || Result == kODRCEndOfFile || TimeToWait == 0)
         return(Result);
      if(TimeToWait != OD_NO_TIMEOUT && ODTimerElapsed(&Timer))
         return(kODRCTimeout);
      if(!ODSyncAPICheckpoint())
         return(kODRCGeneralFailure);
   }
}

/* Return the next bounded wait slice, or zero once the deadline is reached. */
static tODMilliSec ODGetInputDeadlineSlice(
   const tODInputDeadline *pDeadline)
{
   DWORD dwSeconds;
   WORD wMilliseconds;
   DWORD dwSecondDifference;
   tODMilliSec Remaining;

   ODSessionTimeGet(&dwSeconds, &wMilliseconds);
   if(dwSeconds > pDeadline->dwSeconds
      || (dwSeconds == pDeadline->dwSeconds
         && wMilliseconds >= pDeadline->wMilliseconds))
   {
      return(0);
   }

   dwSecondDifference = pDeadline->dwSeconds - dwSeconds;
   if(dwSecondDifference > 1)
      return(50);
   Remaining = dwSecondDifference * 1000UL;
   if(pDeadline->wMilliseconds >= wMilliseconds)
      Remaining += pDeadline->wMilliseconds - wMilliseconds;
   else
      Remaining -= wMilliseconds - pDeadline->wMilliseconds;
   return(Remaining > 50 ? 50 : Remaining);
}

/* Wait for input without ever beginning a queue wait at or after Deadline. */
static tODResult ODGetInputWaitUntil(tODInputEvent *pEvent,
   const tODInputDeadline *pDeadline, tODMilliSec MaxWait)
{
   tODTimer Timer;
   tODMilliSec Slice;
   tODMilliSec RelativeLeft;
   tODResult Result;
#ifdef OD_THREAD_SUPPORT
   unsigned nSavedAPILevel;
#endif

   if(MaxWait != OD_NO_TIMEOUT)
      ODTimerStart(&Timer, MaxWait);

   for(;;)
   {
      Slice = ODGetInputDeadlineSlice(pDeadline);
      if(Slice == 0)
         return(kODRCTimeout);

      if(MaxWait != OD_NO_TIMEOUT)
      {
         RelativeLeft = ODTimerLeft(&Timer);
         if(RelativeLeft == 0)
            return(kODRCTimeout);
         if(Slice > RelativeLeft)
            Slice = RelativeLeft;
      }

#ifdef OD_THREAD_SUPPORT
      nSavedAPILevel = ODSyncAPIRelease();
#endif
      Result = ODInQueueGetNextEvent(hODInputQueue, pEvent, Slice);
#ifdef OD_THREAD_SUPPORT
      ODSyncAPIReacquire(nSavedAPILevel);
#endif
      if(Result == kODRCSuccess || Result == kODRCEndOfFile)
         return(Result);
      if(ODGetInputDeadlineSlice(pDeadline) == 0)
         return(kODRCTimeout);
      if(!ODSyncAPICheckpoint())
         return(kODRCGeneralFailure);
   }
}

/* Use the session clock so a delayed consumer can distinguish a lone
 * Escape from a prefix that has only just arrived. */
static BOOL ODSequenceRecent(const tODInputDeadline *start,
   const tODInputDeadline *end)
{
   DWORD seconds;
   WORD ms;
   if(end)
   {
      seconds = end->dwSeconds;
      ms = end->wMilliseconds;
   }
   else
      ODSessionTimeGet(&seconds, &ms);
   seconds -= start->dwSeconds;
   if(seconds > 1) return FALSE;
   return seconds * 1000UL + ms < (DWORD)start->wMilliseconds + MAX_CHARACTER_LATENCY;
}

#ifdef ODPLAT_NIX
/* Standalone editors share the session key table and inter-byte timeout.
 * The editor owns its buffer and never enters the door input queue. */
int ODTerminalKey(const BYTE *data, unsigned count,
   const tODInputDeadline *stamp, DWORD *key, BOOL *extended)
{
   int n;
   unsigned i, length, best = 0;
   BOOL partial = FALSE;
   *extended = FALSE;
   if(data[0] >= 128)
   {
      n = ODDecodeUTF8(data, count, key);
      if(n > 0) return n;
      if(!n && ODSequenceRecent(stamp, NULL)) return 0;
      *key = 0xfffd;
      return n ? -n : (int)count;
   }

   *key = data[0];
   for(i = 0; i < DIM(aKeySequences); ++i)
   {
      const tODKeySequence *seq = &aKeySequences[i];
      if(seq->bIsControlKey) continue;
      length = (unsigned)strlen(seq->pszSequence);
      if(memcmp(data, seq->pszSequence, count < length ? count : length)) continue;
      if(count < length)
         partial = TRUE;
      else if(length > best)
      {
         *extended = TRUE;
         *key = (BYTE)seq->chExtendedKey;
         best = length;
      }
   }
   if(partial && ODSequenceRecent(stamp, NULL)) return 0;
   return best ? (int)best : 1;
}
#endif

/* Common input translation for relative and absolute public waits. */
static BOOL ODGetInputCore(tODInputEvent *pInputEvent,
   tODMilliSec TimeToWait, WORD wFlags,
   const tODInputDeadline *pDeadline, BOOL literal)
{
   tODInputEvent LastInputEvent;
   int nSequence;
   int nSequenceLen;
   BOOL incremental = (wFlags & OD_INCREMENTAL) != 0;
   tODMilliSec latency = incremental ? 0 : MAX_CHARACTER_LATENCY;

   /* Check for parameter validity. */
   if(pInputEvent == NULL)
   {
      od_control.od_error = ERR_PARAMETER;
      return(FALSE);
   }

   /* The initial kernel poll can spend time decoding protocol traffic.
    * Charge it to finite waits without converting expiry to a zero poll. */
   if(TimeToWait != 0 && TimeToWait != OD_NO_TIMEOUT)
   {
      tODTimer Timer;
      ODTimerStart(&Timer, TimeToWait);
      CALL_KERNEL_IF_NEEDED();
      TimeToWait = ODTimerLeft(&Timer);
      if(TimeToWait == 0) return(FALSE);
   }
   else
      CALL_KERNEL_IF_NEEDED();

   /* If you don't know better, it's a remote char */
   /* Local chars are always correctly received (no ANSI sequences) */
   LastInputEvent.bFromRemote = TRUE;

   if(!bDoorwaySequence && ePendingDoorwayPrefix != kNoDoorwayPrefix
         && !szCurrentSequence[0]) {
      odInputArrival = doorwayTime;
      doorwayRemote = ePendingDoorwayPrefix == kRemoteDoorwayPrefix;
      /* A translated read may have buffered a remote NUL before a raw read. */
      if(literal || (ePendingDoorwayPrefix == kRemoteDoorwayPrefix
            && (wFlags & GETIN_RAW))) {
         pInputEvent->bFromRemote = ePendingDoorwayPrefix == kRemoteDoorwayPrefix;
         ePendingDoorwayPrefix = kNoDoorwayPrefix;
         pInputEvent->EventType = EVENT_CHARACTER;
         pInputEvent->chKeyPress = '\0';
         return(TRUE);
      }
      ePendingDoorwayPrefix = kNoDoorwayPrefix;
      bDoorwaySequence=TRUE;
   }

   /* If no pending input string, wait for the first keystroke */
   if((!szCurrentSequence[0]) && (!bDoorwaySequence)) {
      if(deferred) {
         LastInputEvent = deferredEvent;
         odInputArrival = deferredTime;
         deferred = FALSE;
      }
      else if((pDeadline == NULL
            ? ODGetInputWait(&LastInputEvent, TimeToWait)
            : ODGetInputWaitUntil(&LastInputEvent, pDeadline, TimeToWait))
            != kODRCSuccess) {
         return(FALSE);
      }

      /* Return raw remote bytes and ordinary local keys immediately. */
      if(literal || (LastInputEvent.bFromRemote ? (wFlags & GETIN_RAW)
            : (LastInputEvent.chKeyPress != '\0'))) {
         memcpy(pInputEvent, &LastInputEvent, sizeof(tODInputEvent));
         return(TRUE);
      }

      /* IF the received char is a NULL, this is the start of a doorway char */
      if(!LastInputEvent.chKeyPress) {
         bDoorwaySequence = TRUE;
         doorwayTime = odInputArrival;
         doorwayRemote = LastInputEvent.bFromRemote;
      }
      else {
         sequenceTimes[0] = odInputArrival;
         szCurrentSequence[0]=LastInputEvent.chKeyPress;
         szCurrentSequence[1]=0;
      }
   }

   nSequenceLen=strlen(szCurrentSequence);

   CALL_KERNEL_IF_NEEDED();

   /* If you don't have the start of a sequence, and it's not doorway mode, you have
    * a char.  It's that simple.
    */
   if((!bDoorwaySequence) && (!ODHaveStartOfSequence(wFlags))) {
      pInputEvent->chKeyPress = szCurrentSequence[0];
      pInputEvent->EventType = EVENT_CHARACTER;
      pInputEvent->bFromRemote = LastInputEvent.bFromRemote;
      /* Shift the sequence buffer over one */
      ODShiftSeq(1);
      return(TRUE);
   }

   /* Now... if the current sequence IS the longest valid one, return it
    * immediately.  If it's sequence leftovers, it HAS to be a remote key
    * since local chars are #1 always doorway mode and #2 have no delay
    * betwixt them.
    */
   if((nSequence = ODGetCodeIfLongest(wFlags)) != NO_MATCH) {
      pInputEvent->chKeyPress = aKeySequences[nSequence].chExtendedKey;
      pInputEvent->EventType = EVENT_EXTENDED_KEY;
      pInputEvent->bFromRemote = LastInputEvent.bFromRemote;
      /* Shift the sequence buffer... being sure to copy the terminator */
      ODShiftSeq(strlen(aKeySequences[nSequence].pszSequence));
      return(TRUE);
   }

   if(deferred) goto fallback;

   /* Now, continue adding chars, waiting at MOST MAX_CHARACTER_LATENCY between them */
   CALL_KERNEL_IF_NEEDED();
   while((ePendingDoorwayPrefix == kNoDoorwayPrefix)
            && ((pDeadline == NULL
               ? ODGetInputWait(&LastInputEvent, latency)
               : ODGetInputWaitUntil(&LastInputEvent, pDeadline,
                  MAX_CHARACTER_LATENCY))
            == kODRCSuccess)) {
      /* Match queued bytes by their arrival gap, independent of poll rate. */
      if(incremental && !ODSequenceRecent(bDoorwaySequence ? &doorwayTime
            : &sequenceTimes[nSequenceLen-1], &odInputArrival)) {
         deferredEvent = LastInputEvent;
         deferredTime = odInputArrival;
         deferred = TRUE;
         LastInputEvent.bFromRemote = TRUE;
         goto fallback;
      }

      /* If you are looking for a doorway sequence, any char completes it (honest!) */
      /* Further, thanks to some lack of planning, it's EXACTLY THE SAME as the char,
       * only it's extended.
       */
      if(bDoorwaySequence) {
         memcpy(pInputEvent, &LastInputEvent, sizeof(tODInputEvent));
         pInputEvent->EventType = EVENT_EXTENDED_KEY;
         bDoorwaySequence=FALSE;
         return(TRUE);
      }

      /* If we get a 0, we *WILL BE* looking for a doorway sequence.  But NOT
       * until the current sequence buffer is drained!
       */
      if(LastInputEvent.chKeyPress == 0) {
         doorwayTime = odInputArrival;
         ePendingDoorwayPrefix = LastInputEvent.bFromRemote
            ? kRemoteDoorwayPrefix : kLocalDoorwayPrefix;
         break;
      }

      /* If you have a *local* char, send it immediately */
      if(!LastInputEvent.bFromRemote
#if 0
            && (LastInputEvent.EventType == EVENT_EXTENDED_KEY)) {
#else
            ) {
#endif
         memcpy(pInputEvent, &LastInputEvent, sizeof(tODInputEvent));
         return(TRUE);
      }

      /* Put this char into the sequence buffer */
      sequenceTimes[nSequenceLen] = odInputArrival;
      szCurrentSequence[nSequenceLen++]=LastInputEvent.chKeyPress;
      szCurrentSequence[nSequenceLen]=0;

      /* When you have the longest possible sequence, you ARE done */
      if((nSequence = ODGetCodeIfLongest(wFlags)) != NO_MATCH) {
         pInputEvent->chKeyPress = aKeySequences[nSequence].chExtendedKey;
         pInputEvent->EventType = EVENT_EXTENDED_KEY;
         pInputEvent->bFromRemote = LastInputEvent.bFromRemote;
         /* Shift the sequence buffer... being sure to copy the terminator */
         ODShiftSeq(strlen(aKeySequences[nSequence].pszSequence));
         return(TRUE);
      }
      /* Stop collecting as soon as no key can start with these bytes. */
      if(!ODHaveStartOfSequence(wFlags)) goto fallback;
      CALL_KERNEL_IF_NEEDED();
   }

   if(incremental && ePendingDoorwayPrefix == kNoDoorwayPrefix
      && ODSequenceRecent(bDoorwaySequence ? &doorwayTime : &sequenceTimes[nSequenceLen-1], NULL))
      return FALSE;

fallback:
   /* If we were looking for a doorway sequence, tough, we didn't get it. */
   if(bDoorwaySequence) {
      pInputEvent->chKeyPress = 0;
      pInputEvent->EventType = EVENT_CHARACTER;
      pInputEvent->bFromRemote = doorwayRemote;
      odInputArrival = doorwayTime;
      bDoorwaySequence=FALSE;
      return(TRUE);
   }

   /* Now, if we have any kind of sequence, we'll settle for it. */
   if((nSequence = ODLongestFullCode(wFlags)) != NO_MATCH) {
      pInputEvent->chKeyPress = aKeySequences[nSequence].chExtendedKey;
      pInputEvent->EventType = EVENT_EXTENDED_KEY;
      pInputEvent->bFromRemote = LastInputEvent.bFromRemote;
      /* Shift the sequence buffer... being sure to copy the terminator */
      ODShiftSeq(strlen(aKeySequences[nSequence].pszSequence));
      return(TRUE);
   }

   /* If we don't have a complete sequence, send a single char */
   pInputEvent->chKeyPress = szCurrentSequence[0];
   pInputEvent->EventType = EVENT_CHARACTER;
   pInputEvent->bFromRemote = LastInputEvent.bFromRemote;
   /* Shift the sequence buffer over one */
   ODShiftSeq(1);
   /* Return false if something broke */
   return(pInputEvent->chKeyPress);
}

/* Decode only character events at the point of consumption. A partial
 * character belongs to the session, so even a two-slot queue can make
 * progress and a later byte read can still recover the original input. */
BOOL ODReadInput(tODInputEvent *event,
   tODMilliSec timeout, WORD flags, const tODInputDeadline *deadline,
   BOOL literal)
{
   tODInputEvent input;
   tODTimer timer;
   tODMilliSec wait = timeout;
   BOOL timed = timeout != 0 && timeout != OD_NO_TIMEOUT;
   BOOL bytes = !literal && (flags & (GETIN_RAW | GETIN_UTF8));
   BOOL unicode = (flags & GETIN_UNICODE) != 0;
   DWORD value;
   BYTE eventFlags = 0;
   int decoded, byte, source;
   unsigned i, polls = 0;

   if(!event)
   {
      od_control.od_error = ERR_PARAMETER;
      return FALSE;
   }
   if(timed) ODTimerStart(&timer, timeout);
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   /* Keep polling cheap. A blocking reader must first show its prompt. */
   if(timeout != 0)
   {
      ODCoreFlushOutput(timeout);
      if(timed)
      {
         wait = ODTimerLeft(&timer);
         if(!wait) return FALSE;
      }
   }
#endif
   for(;;)
   {
      if(deadline && !ODGetInputDeadlineSlice(deadline)) return FALSE;
      if(nUTF8 && (bytes || !bInputUTF8 || abUTF8[0] < 0xc2))
      {
         input.EventType = EVENT_CHARACTER;
         input.bFromRemote = TRUE;
         input.chKeyPress = (char)abUTF8[0];
         --nUTF8;
         odInputArrival = utf8Times[0];
         for(i = 0; i < nUTF8; ++i)
         {
            abUTF8[i] = abUTF8[i+1];
            utf8Times[i] = utf8Times[i+1];
         }
         if(bytes || !bInputUTF8)
         {
            value = bytes ? 0 : od_cp437_to_unicode((BYTE)input.chKeyPress);
            break;
         }
         /* A previous raw read took the lead byte. */
         if(unicode)
         {
            input.chKeyPress = 0;
            value = 0xfffdUL;
            eventFlags = OD_INPUT_MALFORMED;
            break;
         }
      }
      else
      {
         if(!ODGetInputCore(&input, wait, nUTF8 ? (WORD)(GETIN_RAW | (flags & OD_INCREMENTAL)) : flags,
               deadline, literal)) return FALSE;
         byte = (BYTE)input.chKeyPress;
         /* Prompt CR completes immediately. Only a paired LF in the same
          * stream disappears. Raw readers still get every byte. */
         /* Local standard input arrives via the communications queue. */
         source = input.bFromRemote && !od_control.od_force_local && od_control.baud != 0;
         if(abPromptCR[source])
         {
            abPromptCR[source] = FALSE;
            if(!literal && !(flags & GETIN_RAW)
               && input.EventType == EVENT_CHARACTER && byte == '\n')
            {
               if(timed)
               {
                  wait = ODTimerLeft(&timer);
                  if(!wait) return FALSE;
               }
               continue;
            }
         }
         if(input.EventType == EVENT_EXTENDED_KEY)
         {
            value = (DWORD)byte;
            break;
         }
         if(bytes || !bInputUTF8 || !input.bFromRemote)
         {
            value = bytes ? 0 : od_cp437_to_unicode((BYTE)byte);
            break;
         }
         utf8Times[nUTF8] = odInputArrival;
         abUTF8[nUTF8++] = (BYTE)byte;
         decoded = ODDecodeUTF8(abUTF8, nUTF8, &value);
         if(decoded)
         {
            if(decoded < 0)
            {
               /* Return the first unrelated byte to the sequence parser.
                * A byte read from its lookahead just freed this slot. */
               if((unsigned)-decoded < nUTF8)
               {
                  if(!byte)
                  {
                     doorwayTime = odInputArrival;
                     ePendingDoorwayPrefix = kRemoteDoorwayPrefix;
                  }
                  else
                  {
                     i = 0;
                     while(szCurrentSequence[i]) ++i;
                     do {
                        szCurrentSequence[i+1] = szCurrentSequence[i];
                        sequenceTimes[i+1] = sequenceTimes[i];
                     }
                     while(i--);
                     szCurrentSequence[0] = (char)byte;
                     sequenceTimes[0] = odInputArrival;
                  }
               }
               value = 0xfffdUL;
               if(unicode) eventFlags = OD_INPUT_MALFORMED;
            }
            nUTF8 = 0;
            byte = od_unicode_to_cp437(value);
            if(byte >= 0 || unicode)
            {
               input.chKeyPress = byte < 0 ? 0 : (char)byte;
               break;
            }
         }
      }
      /* Discarding unmapped input must not restart a timeout or turn an
       * immediate poll into an unbounded drain of a live connection. */
      if(timed)
      {
         wait = ODTimerLeft(&timer);
         if(!wait) return FALSE;
      }
      if(!timeout && ++polls == 64) return FALSE;
   }
   input.btFlags = eventFlags;
   input.dwCodePoint = value;
   *event = input;
   return TRUE;
}

/* Copy immediately after a successful event read, before consuming more
 * input. Never poll the kernel or disturb the diagnostic from that read. */
ODAPIDEF void ODCALL od_get_input_time(DWORD *seconds, WORD *milliseconds)
{
   if(seconds) *seconds = odInputArrival.dwSeconds;
   if(milliseconds) *milliseconds = odInputArrival.wMilliseconds;
}

ODAPIDEF BOOL ODCALL od_poll_input(tODInputEvent *event, WORD flags,
   DWORD *seconds, WORD *milliseconds)
{
   BOOL result;
   if(!bODInitialized) od_init();
   OD_RETURN_IF_SESSION_ENDED(FALSE);
   OD_API_ENTRY();
   result = ODReadInput(event, 0, flags | OD_INCREMENTAL, NULL, FALSE);
   if(result)
   {
      if(seconds) *seconds = odInputArrival.dwSeconds;
      if(milliseconds) *milliseconds = odInputArrival.wMilliseconds;
   }
   OD_API_EXIT();
   return result;
}

/* ----------------------------------------------------------------------------
 * od_get_input()
 *
 * Obtains the next input event with an optional relative timeout.
 */
ODAPIDEF BOOL ODCALL od_get_input(tODInputEvent *pInputEvent,
   tODMilliSec TimeToWait, WORD wFlags)
{
   BOOL bResult;

   TRACE(TRACE_API, "od_get_input()");
   if(!bODInitialized) od_init();
   OD_RETURN_IF_SESSION_ENDED(FALSE);
   OD_API_ENTRY();
   bResult = ODReadInput(pInputEvent, TimeToWait, wFlags, NULL, FALSE);
   OD_API_EXIT();
   return(bResult);
}

/* ----------------------------------------------------------------------------
 * od_get_input_until()
 *
 * Obtains the next input event before an absolute session-time deadline.
 */
ODAPIDEF BOOL ODCALL od_get_input_until(tODInputEvent *pInputEvent,
   DWORD dwSeconds, WORD wMilliseconds, WORD wFlags)
{
   tODInputDeadline Deadline;
   BOOL bResult;

   TRACE(TRACE_API, "od_get_input_until()");
   if(!bODInitialized) od_init();
   OD_RETURN_IF_SESSION_ENDED(FALSE);
   OD_API_ENTRY();

   if(pInputEvent == NULL || wMilliseconds >= 1000U)
   {
      od_control.od_error = ERR_PARAMETER;
      OD_API_EXIT();
      return(FALSE);
   }

   Deadline.dwSeconds = dwSeconds;
   Deadline.wMilliseconds = wMilliseconds;
   if(ODGetInputDeadlineSlice(&Deadline) == 0)
   {
      OD_API_EXIT();
      return(FALSE);
   }
   bResult = ODReadInput(pInputEvent, OD_NO_TIMEOUT, wFlags, &Deadline, FALSE);
   OD_API_EXIT();
   return(bResult);
}

/* Append one already decoded Unicode scalar, without a terminator. */
static unsigned ODPromptEncode(char *out, DWORD ch)
{
   unsigned n, i;
   if(ch < 128)
   {
      *out = (char)ch;
      return 1;
   }
   n = ch < 0x800 ? 2 : (ch < 0x10000UL ? 3 : 4);
   for(i = n - 1; i; --i)
   {
      out[i] = (char)(0x80 | (ch & 63));
      ch >>= 6;
   }
   out[0] = (char)((n == 2 ? 0xc0 : (n == 3 ? 0xe0 : 0xf0)) | ch);
   return n;
}

/* ASCII choice matching must not depend on the host locale. */
static BYTE ODPromptChoice(const char *choices, INT32 c)
{
   int key;
   if(c >= 'a' && c <= 'z') c -= 32;
   while(*choices)
   {
      key = *choices++;
      if(key >= 'a' && key <= 'z') key -= 32;
      if(key == c) return (BYTE)choices[-1];
   }
   return 0;
}

/* Track excess characters separately from visible input. Once the
 * count saturates, only a new line can recover. */
static WORD ODPromptExcess(WORD count, BOOL erase)
{
   if(count == 65535U) return count;
   return erase ? count - 1 : count + 1;
}

ODAPIDEF INT ODCALL od_read_prompt(char *buffer, WORD size,
   const char *choices, const tODReadOptions *options)
{
   tODInputEvent event;
   tODInputDeadline end;
   const tODInputDeadline *deadline = NULL;
   WORD used = 0, flags;
   WORD excess = 0;
   DWORD c;
   unsigned width;
   char bytes[4], echo;
   BYTE fallback = 0;
   const char *p;
   INT status = OD_READ_ERROR;

   if(!buffer || size < 2 || !options) goto invalid;
   buffer[0] = 0;
   flags = options->flags;
   if(!choices || *choices) flags &= ~(OD_READ_CONTROLS | OD_READ_CP437_ONLY);
   if(options->cancel > 0x10ffffUL ||
      (options->cancel >= 0xd800 && options->cancel <= 0xdfff)) goto invalid;
   if(options->mask && (options->mask < 32 || options->mask == 127))
      goto invalid;
   if(choices)
      for(p = choices; *p; ++p)
         if((BYTE)*p < 32 || (BYTE)*p > 126) goto invalid;
   if(flags & OD_READ_DEFAULT)
   {
      if(!choices) goto invalid;
      fallback = ODPromptChoice(choices, options->default_value);
      if(!fallback) goto invalid;
   }
   if(flags & OD_READ_DEADLINE)
   {
      if(options->milliseconds >= 1000) goto invalid;
      end.dwSeconds = options->seconds;
      end.wMilliseconds = options->milliseconds;
      deadline = &end;
   }

   OD_API_ENTRY();
   /* A caller switching from another line editor may have already
    * consumed the CR of a CRLF pair on either stream. */
   if(flags & OD_READ_LOCAL_CR) abPromptCR[0] = TRUE;
   if(flags & OD_READ_REMOTE_CR) abPromptCR[1] = TRUE;
   while(eODLifecycleState == kODLifecycleActive)
   {
      if(!ODReadInput(&event, OD_NO_TIMEOUT, GETIN_UNICODE | GETIN_RAWCTRL,
            deadline, FALSE))
      {
         if(deadline) status = OD_READ_TIMEOUT;
         break;
      }
      if(event.EventType != EVENT_CHARACTER) continue;
      c = event.dwCodePoint;
      if(c == '\r')
      {
         int source = event.bFromRemote && !od_control.od_force_local && od_control.baud != 0;
         abPromptCR[source] = TRUE;
      }
      if(options->cancel && c == options->cancel)
      {
         status = OD_READ_CANCELLED;
         break;
      }
      if(c == '\r' || c == '\n')
      {
         if(!choices)
         {
            status = excess ? OD_READ_INVALID : OD_READ_OK;
            break;
         }
         if(*choices && !fallback) continue;
         c = fallback ? fallback : '\r';
      }
      else if(flags & OD_READ_CONTROLS)
      {
         /* A terminated response cannot carry an embedded NUL. */
         if(!c) continue;
      }
      else if(c == 8 || c == 127)
      {
         if(!choices && !(flags & OD_READ_NO_EDIT))
         {
            if(excess) excess = ODPromptExcess(excess, TRUE);
            else if(used)
            {
               do { --used; }
               while((flags & OD_READ_UTF8) && (buffer[used] & 0xc0) == 0x80);
               if(flags & OD_READ_ECHO) od_disp("\b \b", 3, TRUE);
            }
         }
         continue;
      }
      else if(c < 32 || (c >= 128 && c < 160)) continue;
      else if(choices && *choices)
      {
         c = ODPromptChoice(choices, (INT32)c);
         if(!c) continue;
      }

      echo = choices && *choices ? (char)c : event.chKeyPress;
      if(c == '\r') echo = '\r';
      if((flags & OD_READ_CP437_ONLY) && !echo) continue;
      if(flags & OD_READ_UTF8)
         width = ODPromptEncode(bytes, c);
      else
      {
         bytes[0] = echo;
         width = echo ? 1 : 0;
      }
      if(!width || excess || width >= (unsigned)(size - used))
      {
         if(choices)
         {
            status = OD_READ_INVALID;
            break;
         }
         if(!(flags & OD_READ_DISCARD)) excess = ODPromptExcess(excess, FALSE);
         continue;
      }
      memcpy(buffer + used, bytes, width);
      used += width;
      if((flags & OD_READ_ECHO) && c != '\r')
      {
         if(options->mask) echo = (char)options->mask;
         if(!echo) echo = '?';
         od_disp(&echo, 1, TRUE);
      }
      if(choices)
      {
         status = OD_READ_OK;
         break;
      }
   }

   if((flags & OD_READ_NEWLINE) && (status == OD_READ_OK || status == OD_READ_INVALID))
      od_disp("\r\n", 2, TRUE);
   OD_API_EXIT();
   if(eODLifecycleState != kODLifecycleActive) status = OD_READ_ERROR;
   buffer[status == OD_READ_OK ? used : 0] = 0;
   return status;

invalid:
   od_control.od_error = ERR_PARAMETER;
   return OD_READ_ERROR;
}

ODAPIDEF INT ODCALL od_read_integer(INT32 *result, INT32 minimum,
   INT32 maximum, const char *invalid, const tODReadOptions *options)
{
   return od_read_integer_styled(result, minimum, maximum, invalid, options, -1);
}

ODAPIDEF INT ODCALL od_read_integer_styled(INT32 *result, INT32 minimum,
   INT32 maximum, const char *invalid, const tODReadOptions *options, INT attribute)
{
   tODReadOptions line;
   char text[12], *p;
   INT status;
   BOOL negative;
   INT32 value;
   DWORD magnitude, limit;

   if(!result || !options || minimum > maximum || attribute < -1 || attribute > 255 ||
      ((options->flags & OD_READ_DEFAULT)
       && (options->default_value < minimum || options->default_value > maximum)))
   {
      od_control.od_error = ERR_PARAMETER;
      return OD_READ_ERROR;
   }

   line = *options;
   line.flags &= ~(OD_READ_DEFAULT | OD_READ_UTF8 | OD_READ_DISCARD | OD_READ_CONTROLS);
   for(;;)
   {
      status = od_read_prompt(text, sizeof(text), NULL, &line);
      line.flags &= ~(OD_READ_LOCAL_CR | OD_READ_REMOTE_CR);
      if(status == OD_READ_INVALID) goto retry;
      if(status != OD_READ_OK) return status;

      p = text;
      if(!*p && (options->flags & OD_READ_DEFAULT))
      {
         *result = options->default_value;
         return OD_READ_OK;
      }

      negative = *p == '-';
      if(negative || *p == '+') ++p;
      if(!*p) goto retry;
      magnitude = 0;
      limit = negative ? 2147483648UL : 2147483647UL;
      while(*p)
      {
         if(*p < '0' || *p > '9') goto retry;
         if(magnitude > (limit - (*p - '0')) / 10) goto retry;
         magnitude = magnitude * 10 + (*p++ - '0');
      }
      /* No signed negation or narrowing conversion of 2147483648. */
      if(magnitude == 2147483648UL) value = -2147483647L - 1;
      else value = negative ? -(INT32)magnitude : (INT32)magnitude;
      if(value >= minimum && value <= maximum)
      {
         *result = value;
         return OD_READ_OK;
      }

retry:
      if(!invalid) return OD_READ_INVALID;
      if(*invalid)
      {
         if(attribute < 0) od_disp_str(invalid);
         else od_write_literal(invalid, (INT)strlen(invalid), attribute);
      }
      if(eODLifecycleState != kODLifecycleActive) return OD_READ_ERROR;
   }
}

/* ----------------------------------------------------------------------------
 * ODLongestFullCode()                                 *** PRIVATE FUNCTION ***
 *
 * Return the index of the longest full code that matches the start of the
 * sequence buffer
 *
 * Parameters: wFlags from od_get_input()
 *
 *     Return: void
 */
static int ODLongestFullCode(WORD wFlags)
{
   int CurrLen=0;
   int seqlen;
   size_t i;
   int retval=NO_MATCH;;

   if(wFlags & GETIN_RAW)
      return(NO_MATCH);
   for(i = 0; i < DIM(aKeySequences); ++i) {
      if((wFlags & GETIN_RAWCTRL) && aKeySequences[i].bIsControlKey) {
         continue;
      }
      seqlen=strlen(aKeySequences[i].pszSequence);
      if(seqlen>CurrLen) {
         if(strncmp(aKeySequences[i].pszSequence, szCurrentSequence, seqlen)==0) {
            retval=(int)i;
            CurrLen=seqlen;
         }
      }
   }

   return(retval);
}

/* ----------------------------------------------------------------------------
 * ODHaveStartOfSequence()                             *** PRIVATE FUNCTION ***
 *
 * If the current sequence buffer is the start of a valid sequence, return TRUE
 *
 * Parameters: wFlags from od_get_input()
 *
 *     Return: void
 */
static int ODHaveStartOfSequence(WORD wFlags)
{
   int seqlen1;
   int seqlen2;
   size_t i;

   if(wFlags & GETIN_RAW)
      return(FALSE);
   seqlen1=strlen(szCurrentSequence);
   for(i = 0; i < DIM(aKeySequences); ++i) {
      if((wFlags & GETIN_RAWCTRL) && aKeySequences[i].bIsControlKey) {
         continue;
      }
      seqlen2=strlen(aKeySequences[i].pszSequence);
      if(seqlen1<seqlen2)
         seqlen2=seqlen1;
      if(strncmp(aKeySequences[i].pszSequence, szCurrentSequence, seqlen2)==0) {
         return(TRUE);
      }
   }

   return(FALSE);
}

/* ----------------------------------------------------------------------------
 * ODGetCodeIfLongest()                                *** PRIVATE FUNCTION ***
 *
 * Returns the index of the entry in the sequence buffer only if there
 * are no longer sequences that could start the same way.
 *
 * Parameters: wFlags from od_get_input()
 *
 *     Return: void
 */
static int ODGetCodeIfLongest(WORD wFlags)
{
   int CurrLen=0;
   int seqlen1;
   int seqlen2;
   size_t i;
   int retval=NO_MATCH;;

   if(wFlags & GETIN_RAW)
      return(NO_MATCH);
   seqlen1=strlen(szCurrentSequence);
   for(i = 0; i < DIM(aKeySequences); ++i) {
      if((wFlags & GETIN_RAWCTRL) && aKeySequences[i].bIsControlKey) {
         continue;
      }
      seqlen2=strlen(aKeySequences[i].pszSequence);
      if(seqlen2>CurrLen) {
         if(seqlen2<=seqlen1) {	/* The sequence would be completed in buffer */
            if(strncmp(aKeySequences[i].pszSequence, szCurrentSequence, seqlen2)==0) {
               retval=(int)i;
               CurrLen=seqlen2;
            }
         }
         else {		/* Possible partial sequence */
            if(strncmp(aKeySequences[i].pszSequence, szCurrentSequence, seqlen1)==0) {
               return(NO_MATCH);
            }
         }
      }
   }

   return(retval);
}

/* ----------------------------------------------------------------------------
 * ODShiftSeq()                                        *** PRIVATE FUNCTION ***
 *
 * Shifts szCurrentSequence left the specified number of chars
 *
 * Parameters: int chars to shift
 *
 *     Return: void
 */
static void ODShiftSeq(int chars)
{
   char *in;
   char *out;

   if(!chars)
      return;
   out=szCurrentSequence;
   in=out+chars;

   if(in>strchr(szCurrentSequence,0))
      return;
   odInputArrival = sequenceTimes[chars-1];
   while(*in) {
      sequenceTimes[out-szCurrentSequence] = sequenceTimes[in-szCurrentSequence];
      *(out++)=*(in++);
   }
   *out=*in;
}

ODAPIDEF INT ODCALL od_pause(DWORD *key, const char *message,
   BOOL enter_only, const tODReadOptions *options)
{
   tODInputEvent event;
   tODInputDeadline end;
   const tODInputDeadline *deadline = NULL;
   INT status = OD_READ_ERROR;
   DWORD c = 0;

   if(!key || !options ||
      ((options->flags & OD_READ_DEADLINE) && options->milliseconds >= 1000))
   {
      od_control.od_error = ERR_PARAMETER;
      return OD_READ_ERROR;
   }
   if(options->flags & OD_READ_DEADLINE)
   {
      end.dwSeconds = options->seconds;
      end.wMilliseconds = options->milliseconds;
      deadline = &end;
   }
   OD_API_ENTRY();
   if(options->flags & OD_READ_LOCAL_CR) abPromptCR[0] = TRUE;
   if(options->flags & OD_READ_REMOTE_CR) abPromptCR[1] = TRUE;
   if(!message)
      message = enter_only ? od_control.od_press_key : "Press any key to continue";
   if(message && *message)
   {
      if(options->flags & OD_PAUSE_ATTRIBUTE)
         od_write_literal(message, (INT)strlen(message), options->mask);
      else
         od_disp_str(message);
   }
   while(eODLifecycleState == kODLifecycleActive)
   {
      if(!ODReadInput(&event, OD_NO_TIMEOUT, GETIN_UNICODE | GETIN_RAWCTRL,
            deadline, FALSE))
      {
         if(deadline) status = OD_READ_TIMEOUT;
         break;
      }
      c = event.EventType == EVENT_CHARACTER ? event.dwCodePoint : 0;
      if(c == '\r' || c == '\n')
      {
         int source = event.bFromRemote && !od_control.od_force_local && od_control.baud != 0;
         abPromptCR[source] = c == '\r';
         c = '\r';
      }
      else if(enter_only) continue;
      if(!(options->flags & OD_PAUSE_INLINE)) od_disp_str("\r\n");
      status = OD_READ_OK;
      break;
   }
   OD_API_EXIT();
   if(eODLifecycleState != kODLifecycleActive) return OD_READ_ERROR;
   if(status == OD_READ_OK) *key = c;
   return status;
}

ODAPIDEF INT ODCALL od_select_page(DWORD *index, const char *const *items,
   WORD count, const tODChoicePage *page, const tODReadOptions *options)
{
   static const char numbers[] = "1. 2. 3. 4. 5. 6. 7. 8. 9. ";
   tODLiteralRun runs[31];
   tODReadOptions o;
   char keys[13], answer[2];
   INT status, j = 0;
   WORD i;
   DWORD left;

   if(!index || !items || !page || !options) goto invalid;
   if(!page->size || page->size > 9 || page->first >= page->total
      || page->first % page->size) goto invalid;
   left = page->total - page->first;
   if(count != (left < page->size ? left : page->size)) goto invalid;
   for(i = 0; i < count; ++i)
   {
      if(!items[i]) goto invalid;
      keys[i] = (char)('1' + i);
      runs[j].data = numbers + 3*i;
      runs[j].size = 3;
      runs[j++].attribute = page->label_attribute;
      runs[j].data = items[i];
      runs[j].size = (INT)strlen(items[i]);
      runs[j++].attribute = page->label_attribute;
      runs[j].data = "\r\n";
      runs[j].size = 2;
      runs[j++].attribute = page->label_attribute;
   }
   if(page->first)
   {
      keys[i++] = 'P';
      runs[j++].data = page->previous ? page->previous : "[P]rev ";
   }
   if(left > count)
   {
      keys[i++] = 'N';
      runs[j++].data = page->next ? page->next : "[N]ext ";
   }
   keys[i++] = 'Q';
   keys[i] = 0;
   runs[j++].data = page->quit ? page->quit : "[Q]uit";
   runs[j++].data = "\r\n";
   for(i = count * 3; i < j; ++i)
   {
      runs[i].size = (INT)strlen(runs[i].data);
      runs[i].attribute = page->prompt_attribute;
   }
   if(!od_print_batch(runs, j)) return OD_READ_ERROR;
   o = *options;
   o.flags &= OD_READ_DEADLINE | OD_READ_LOCAL_CR | OD_READ_REMOTE_CR;
   o.mask = 0;
   o.cancel = 27;
   status = od_read_prompt(answer, sizeof(answer), keys, &o);
   if(status != OD_READ_OK) return status;
   if(*answer == 'Q') return OD_READ_CANCELLED;
   if(*answer == 'P') *index = page->first - page->size;
   else if(*answer == 'N') *index = page->first + count;
   else
   {
      *index = page->first + (*answer - '1');
      return OD_READ_OK;
   }
   return OD_READ_PAGE;
invalid:
   od_control.od_error = ERR_PARAMETER;
   return OD_READ_ERROR;
}

ODAPIDEF INT ODCALL od_select(WORD *index, const char *const *items,
   WORD count, WORD page_size, const tODReadOptions *options)
{
   tODReadOptions o;
   WORD start = 0, n, i;
   char prefix[4] = "1. ", keys[13], answer[2];
   INT status;

   if(!index || !items || !count || !page_size || page_size > 9 || !options)
      goto invalid;
   for(i = 0; i < count; ++i)
      if(!items[i]) goto invalid;
   o = *options;
   o.flags &= OD_READ_DEADLINE | OD_READ_LOCAL_CR | OD_READ_REMOTE_CR;
   o.mask = 0;
   o.cancel = 27;
   for(;;)
   {
      n = count - start;
      if(n > page_size) n = page_size;
      for(i = 0; i < n; ++i)
      {
         keys[i] = prefix[0] = (char)('1' + i);
         od_disp_str(prefix);
         od_disp_str(items[start+i]);
         od_disp_str("\r\n");
         if(eODLifecycleState != kODLifecycleActive) return OD_READ_ERROR;
      }
      if(start)
      {
         keys[i++] = 'P';
         od_disp_str("[P]rev ");
      }
      if(start + n < count)
      {
         keys[i++] = 'N';
         od_disp_str("[N]ext ");
      }
      keys[i++] = 'Q';
      keys[i] = 0;
      od_disp_str("[Q]uit\r\n");
      status = od_read_prompt(answer, sizeof(answer), keys, &o);
      if(status != OD_READ_OK) return status;
      o.flags &= OD_READ_DEADLINE;
      if(*answer == 'Q') return OD_READ_CANCELLED;
      if(*answer == 'P') start -= page_size;
      else if(*answer == 'N') start += page_size;
      else
      {
         *index = start + (*answer - '1');
         return OD_READ_OK;
      }
   }
invalid:
   od_control.od_error = ERR_PARAMETER;
   return OD_READ_ERROR;
}
