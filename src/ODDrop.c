/* SPDX-License-Identifier: LGPL-2.0-or-later
 * DOORDROP.INI 1.0 launcher records and Wildcat DOOR.SYS companions. */
#define BUILDING_OPENDOORS

#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>
#include "OpenDoor.h"
#include "ODGen.h"
#include "ODStr.h"
#include "ODCom.h"
#include "ODInEx.h"
#include "ODUtil.h"
#include "ODCP437.h"
#ifdef ODPLAT_NIX
#include <dirent.h>
#endif

BOOL bDoorDropMute;
BOOL bDoorDropMono;
BOOL bDoorDropColumns, bDoorDropRows;
WORD wDoorDropIdle;
DWORD dwTimeLeft;

/* Names are unique across sections. Keep the required groups contiguous. */
enum {
   FileTime, Software, SystemName, Sysop, Node, Comm,
   Charset, Alias, Number, UserKey, Terminal, Columns, Rows,
   FileUTF8, RealName, Location, Role, Level, Rip, Mono, Pause, Expert,
   Sound, Display, TimeLeft, Idle, Handle, Port, Base, Irq, Rate, KeyCount
};
static const char * const keys[KeyCount] = {
   "FILE_TIME", "SYS_SOFTWARE", "SYS_NAME", "SYS_OP", "SYS_NODE_NUM", "COMM_TYPE",
   "COMM_CHARSET", "USER_ALIAS", "USER_NUMBER", "USER_KEY", "TERM_TYPE",
   "TERM_COLS", "TERM_ROWS", "FILE_UTF8", "USER_REALNAME", "USER_LOCATION",
   "USER_ROLE", "X_SBBS_LEVEL", "TERM_RIP", "TERM_MONO", "PREF_PAUSE",
   "PREF_EXPERT", "PREF_SOUND", "LOCAL_DISPLAY", "TIME_LEFT", "IDLE_LIMIT",
   "COMM_HANDLE", "COMM_PORT", "UART_BASE", "UART_IRQ", "COMM_RATE"
};

/* Bounded heap storage, independent of the size of unknown sections. */
typedef struct {
   /* A 255-byte line includes a key and '='. Avoid a 256-byte stride,
    * which Turbo C 2.01 miscompiles when indexing through a far pointer. */
   char value[KeyCount][255];
   DWORD number[KeyCount];
   BYTE seen[KeyCount];
   char line[257];
   DWORD_PTR handle;
   tComMethod method;
} tDoorDrop;

DWORD ODDropRemaining(void)
{
   DWORD elapsed;
   ODSessionTimeGet(&elapsed, NULL);
   return elapsed < dwTimeLeft ? dwTimeLeft - elapsed : 0;
}

static BOOL ODDropRead(FILE *file, tDoorDrop *record)
{
   int ch;
   unsigned length = 0;
   unsigned i;
   char *line = record->line;
   char *equals;

   for(;;)
   {
      ch = fgetc(file);
      if(ch == 0) return FALSE;
      if(ch != '\n' && ch != EOF && ch != 26)
      {
         if(length == 256) return FALSE;
         line[length++] = (char)ch;
         continue;
      }
      if(length && line[length - 1] == '\r') --length;
      if(length > 255) return FALSE;
      line[length] = 0;
      equals = strchr(line, '=');
      if(equals != NULL)
      {
         *equals++ = 0;
         for(i = 0; i < KeyCount; ++i)
         {
            if(strcmp(line, keys[i]) != 0) continue;
            if(!record->seen[i])
            {
               strcpy(record->value[i], equals);
               record->seen[i] = TRUE;
            }
            break;
         }
      }
      if(ch != '\n') break;
      length = 0;
   }
   return !ferror(file);
}

/* Use long arithmetic on 16-bit compilers. */
static BOOL ODDropNumber(const char *text, DWORD *result)
{
   DWORD n = 0;
   unsigned digit;
   if(!*text) return FALSE;
   if(*text == '0' && text[1]) return FALSE;
   while(*text)
   {
      digit = (unsigned)(*text++ - '0');
      if(digit > 9) return FALSE;
      if(n > (2147483647UL - digit) / 10) return FALSE;
      n = n * 10 + digit;
   }
   *result = n;
   return TRUE;
}

static BOOL ODDropText(const char *text, BOOL utf8)
{
   unsigned left = (unsigned)strlen(text);
   DWORD c;
   int size;
   if(!left) return FALSE;
   if(text[0] == ' ' || text[left - 1] == ' ') return FALSE;
   while(left)
   {
      if(utf8)
      {
         size = ODDecodeUTF8((const BYTE *)text, left, &c);
         if(size <= 0) return FALSE;
         if(c >= 128 && c <= 160) return FALSE;
         if(c >= 0x2028 && c <= 0x202e) return FALSE;
         if(c >= 0x2066 && c <= 0x2069) return FALSE;
      }
      else
      {
         c = (BYTE)*text;
         if(c == 255) return FALSE;
         size = 1;
      }
      if(c < 32 || c == 127) return FALSE;
      text += size;
      left -= size;
   }
   return TRUE;
}

static BOOL ODDropKey(const char *text)
{
#define KEY_ALNUM "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
   size_t n = strlen(text);
   if(n == 0 || n > 64) return FALSE;
   if(!strchr(KEY_ALNUM, *text)) return FALSE;
   return strspn(text, KEY_ALNUM "._-") == n;
#undef KEY_ALNUM
}

/* Resolve exactly the requested transport. Zero can be a valid descriptor. */
static BOOL ODDropConnection(tDoorDrop *r)
{
   const char *type = r->value[Comm];
   if(strcmp(type, "local") == 0)
   {
#ifdef ODPLAT_NIX
      r->method = kComMethodStdIO;
#endif
      return TRUE;
   }
   if(strcmp(r->value[Charset], "CP437") != 0
      && strcmp(r->value[Charset], "UTF-8") != 0)
      return FALSE;
#ifdef ODPLAT_NIX
   if(strcmp(type, "stdio") == 0)
   {
      r->method = kComMethodStdIO;
      return TRUE;
   }
#endif
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   if(strcmp(type, "socket") == 0)
      r->method = kComMethodSocket;
   else if(strcmp(type, "telnet") == 0)
      r->method = kComMethodTelnetSocket;
   else if(strcmp(type, "serial") == 0)
   {
#ifdef ODPLAT_NIX
      r->method = kComMethodStdIO;
#else
      r->method = kComMethodWin32;
#endif
   }
   else return FALSE;
   if(r->value[Handle][0] == '+') return FALSE;
   if(r->value[Handle][0] == '0' && r->value[Handle][1]) return FALSE;
   if(!ODParseOpenHandle(r->value[Handle], &r->handle)) return FALSE;
#ifdef ODPLAT_NIX
   if(r->handle > (DWORD_PTR)INT_MAX) return FALSE;
#else
   if(r->handle == (DWORD_PTR)-1) return FALSE;
#endif
#else
   if(!r->number[Port] || r->number[Port] > 255) return FALSE;
   if(strcmp(type, "fossil") == 0)
      r->method = kComMethodFOSSIL;
   else if(strcmp(type, "uart") == 0)
   {
      if(!r->number[Base] || r->number[Base] > 65535UL) return FALSE;
      if(!r->seen[Irq] || r->number[Irq] > 15) return FALSE;
      r->method = kComMethodUART;
   }
   else return FALSE;
#endif
   return TRUE;
}

static const BYTE numericKeys[] = { Node, Number, Columns, Rows, FileUTF8,
   Level, Mono, Pause, Expert, Sound, Display, TimeLeft, Idle, Port,
   Base, Irq, Rate };
static const BYTE textKeys[] = { Software, SystemName, Sysop, Alias,
   RealName, Location };

static BOOL ODDropValidate(tDoorDrop *r)
{
   unsigned i, key;
   unsigned last = strcmp(r->value[Comm], "local") == 0 ? Comm : Rows;
   for(i = 0; i <= last; ++i)
      if(!r->value[i][0]) return FALSE;
   for(i = 0; i < DIM(numericKeys); ++i)
   {
      key = numericKeys[i];
      if(r->seen[key] && !ODDropNumber(r->value[key], &r->number[key]))
         return FALSE;
   }
   if(r->number[Node] > 65535UL) return FALSE;
   if(r->number[Level] > 99) return FALSE;
   if(!r->seen[Columns]) r->number[Columns] = 80;
   if(!r->seen[Rows]) r->number[Rows] = 24;
   for(i = Columns; i <= Rows; ++i)
      if(!r->number[i] || r->number[i] > 65535UL) return FALSE;
   if(r->seen[UserKey] && !ODDropKey(r->value[UserKey])) return FALSE;
   for(i = 0; i < DIM(textKeys); ++i)
   {
      key = textKeys[i];
      if(r->seen[key] && !ODDropText(r->value[key], r->number[FileUTF8] != 0))
         return FALSE;
   }
   return ODDropConnection(r);
}

/* Convert once on ingestion. The wire encoding is independent of FILE_UTF8. */
static void ODDropApply(tDoorDrop *r)
{
   BOOL local = strcmp(r->value[Comm], "local") == 0;
   BOOL utf8 = strcmp(r->value[Charset], "UTF-8") == 0;
   unsigned i;
   struct {
      unsigned key;
      char *dest;
      size_t size;
   } fields[] = {
      { SystemName, od_control.system_name, sizeof(od_control.system_name) },
      { Sysop, od_control.sysop_name, sizeof(od_control.sysop_name) },
      { Alias, od_control.user_handle, sizeof(od_control.user_handle) },
      { RealName, od_control.user_name, sizeof(od_control.user_name) },
      { Location, od_control.user_location, sizeof(od_control.user_location) }
   };

   if(!r->seen[RealName])
      fields[3].key = r->seen[Alias] ? Alias : Sysop;
   for(i = 0; i < DIM(fields); ++i)
   {
      char *source = r->value[fields[i].key];
      if(r->number[FileUTF8] != 0)
         ODBBSDevCopyText(fields[i].dest, fields[i].size, source);
      else
         od_cp437_to_utf8(fields[i].dest, fields[i].size, source);
   }

   od_control.od_node = (WORD)r->number[Node];
   strcpy(odSourceNumber, r->value[Number]);
   od_control.user_num = r->number[Number] > 65535UL ? 0 : (WORD)r->number[Number];
   od_control.user_security = (WORD)r->number[Level];
   bIsSysop = strcmp(r->value[Role], "sysop") == 0;
   bIsCoSysop = strcmp(r->value[Role], "cosysop") == 0;
   bDoorDropColumns = r->seen[Columns];
   bDoorDropRows = r->seen[Rows];
   od_control.user_screenwidth = (WORD)r->number[Columns];
   od_control.user_screen_length = (WORD)r->number[Rows];
   od_control.user_avatar = strcmp(r->value[Terminal], "avatar") == 0;
   od_control.user_ansi = od_control.user_avatar || strcmp(r->value[Terminal], "ansi") == 0;
   od_control.user_rip = strcmp(r->value[Terminal], "ansi") == 0 && r->value[Rip][0] != 0;
   od_control.user_expert = r->number[Expert] != 0;
   od_control.od_page_pausing = !r->seen[Pause] || r->number[Pause] != 0;
   bDoorDropMono = r->number[Mono] != 0;
   bDoorDropMute = r->seen[Sound] && !r->number[Sound];
   if(!local && r->seen[Display] && !r->number[Display])
      od_control.od_silent_mode = TRUE;
   wDoorDropIdle = r->number[Idle] > 32767 ? 0 : (WORD)r->number[Idle];
   bLauncherDeadlineSet = r->seen[TimeLeft];
   dwTimeLeft = r->number[TimeLeft];
   od_control.user_timelimit = OD_TIMELIMIT_MAX;
   od_control.od_force_local = local;
   od_control.od_use_socket = r->method == kComMethodSocket
      || r->method == kComMethodTelnetSocket;
   od_control.od_open_handle = r->handle;
   bLauncherOpenHandleSet = od_control.od_use_socket
      || strcmp(r->value[Comm], "serial") == 0;
   nLauncherComMethod = r->method;
   bLauncherSession = TRUE;
   nForcedPort = -1;
   dwForcedBPS = 1;
   od_control.od_no_fossil = r->method == kComMethodUART;
   od_control.od_cp437_to_utf8_out = utf8;
   od_set_input_utf8(utf8);
   od_set_user_8bit(TRUE);
#ifdef ODPLAT_NIX
   od_control.baud = 1;
#else
   od_control.baud = local ? 0 : 1;
#endif
#if defined(ODPLAT_DOS) || defined(ODPLAT_DOS32)
   if(!local)
   {
      od_control.port = (INT16)(r->number[Port] - 1);
      od_control.od_com_address = (INT16)r->number[Base];
      od_control.od_com_irq = (BYTE)r->number[Irq];
      if(r->number[Rate]) od_control.baud = r->number[Rate];
      else od_control.od_disable |= DIS_BPS_SETTING;
   }
#endif
}

BOOL ODInitReadDoorDrop(char *path, tODLaunch *launch)
{
   tDoorDrop *record;
   FILE *file;
   BOOL valid;
   if(launch && !path)
   {
      record = (tDoorDrop *)launch->storage;
      valid = TRUE;
      goto apply;
   }
   if(!path || !*path)
      return FALSE;
   file = fopen(path, "rb");
   if(!file)
   {
      if(launch)
      {
         launch->failure = errno == ENOENT ? OD_DROP_MISSING : OD_DROP_IO;
         launch->issue = "DOORDROP.INI open";
      }
      return FALSE;
   }
   record = (tDoorDrop *)calloc(1, sizeof(*record));
   valid = record != NULL && ODDropRead(file, record);
   if(launch)
      launch->failure = ferror(file) ? OD_DROP_IO : OD_DROP_INVALID;
   fclose(file);
   if(valid) valid = ODDropValidate(record);
   if(launch && valid)
   {
      launch->storage = record;
      launch->info.utf8 = record->number[FileUTF8] != 0;
      launch->info.name = record->value[RealName];
      launch->info.alias = record->value[Alias];
      launch->info.id = record->value[UserKey];
      launch->info.number = record->value[Number];
      launch->info.node = record->value[Node];
      launch->info.connection = record->value[Comm];
      launch->info.endpoint = record->value[Handle];
      return TRUE;
   }
apply:
   if(valid)
   {
      pszLauncherStorage = (char *)malloc(65);
      if(!pszLauncherStorage) valid = FALSE;
      else
      {
         strcpy(pszLauncherStorage, record->value[UserKey]);
         pszLauncherUserID = pszLauncherStorage;
         ODDropApply(record);
      }
   }
   if(path) free(record);
   return valid;
}

/* Read complete physical fields. An overlong name must never shift the
 * interpretation of every following field. Preserve the original bytes. */
static BOOL ODLaunchLines(FILE *file, tODTextRecord *r)
{
   int ch;
   unsigned length = 0;
   r->count = 0;
   for(;;)
   {
      ch = fgetc(file);
      if(ch == 0) return FALSE;
      if(ch == '\r')
      {
         ch = fgetc(file);
         if(ch != '\n') return FALSE;
      }
      if(ch == EOF || ch == 26)
      {
         if(length) ++r->count;
         return !ferror(file);
      }
      if(r->count == DIM(r->line)) return FALSE;
      if(ch == '\n')
      {
         r->line[r->count++][length] = 0;
         length = 0;
         continue;
      }
      if(length == sizeof(r->line[0]) - 1) return FALSE;
      r->line[r->count][length++] = (char)ch;
      r->line[r->count][length] = 0;
   }
}

static BOOL ODLaunchDoor32(tODLaunch *launch, BOOL allowBlankAccount)
{
   static const DWORD_PTR maximum[] = {
      2, (DWORD_PTR)-1, 0xffffffffUL, 0, 2147483647UL, 0, 0,
      65535UL, 32767, 3, 65535UL
   };
   static const char * const label[] = {
      "connection", "endpoint", "baud", "", "account number", "", "",
      "security", "minutes", "graphics", "node"
   };
   static const char * const methods[] = {"local", "serial", "telnet"};
   tODTextRecord *r = (tODTextRecord *)launch->storage;
   unsigned i;
   launch->issue = "DOOR32.SYS line count";
   if(r->count < DIM(maximum)) return FALSE;
   for(i = 0; i < DIM(maximum); ++i)
   {
      if(!maximum[i]) continue;
      if(i == 1 && !r->value[0]) continue;
      if(i == 4 && allowBlankAccount && !*r->line[i])
      {
         /* Only the legacy control field needs a numeric projection. */
         r->value[i] = 0;
         continue;
      }
      launch->issue = label[i];
      if(*r->line[i] == '+') return FALSE;
      if(!ODParseOpenHandle(r->line[i], &r->value[i])) return FALSE;
      if(r->value[i] > maximum[i]) return FALSE;
   }
   launch->issue = "caller name or alias";
   if(!*r->line[5] && !*r->line[6]) return FALSE;
   launch->info.id = launch->info.number = r->line[4];
   launch->info.name = r->line[5];
   launch->info.alias = r->line[6];
   launch->info.connection = methods[r->value[0]];
   launch->info.endpoint = r->line[1];
   launch->info.node = r->line[10];
   return TRUE;
}

static INT ODLaunchNode(const char *path)
{
   size_t length = strlen(path);
   char ch;
   if(length < 12) return -1;
   ch = path[length - 5];
   if(ch >= '0' && ch <= '9') return ch - '0';
   if(ch >= 'a' && ch <= 'z') return ch - 'a' + 10;
   if(ch >= 'A' && ch <= 'Z') return ch - 'A' + 10;
   return -1;
}

static INT ODLaunchType(const char *path);

/* Physical line numbers are one-based. Zero denotes an absent field. */
static BOOL ODDescribeLegacy(tODLaunch *launch)
{
   static const struct {
      BYTE format, reader, minimum, name, alias, number, node, port, level, time;
   } layouts[] = {
      {DORINFO1, FOUND_DORINFO1_DEF, 12, 7, 0, 0, 0, 4, 11, 12},
      {CHAINTXT, FOUND_CHAIN_TXT, 30, 3, 2, 1, 0, 21, 11, 16},
      {SFDOORSDAT, FOUND_SFDOORS_DAT, 32, 2, 0, 1, 24, 6, 11, 7},
      {CALLINFO, FOUND_CALLINFO_BBS, 31, 1, 0, 0, 0, 29, 4, 5},
      {TRIBBSSYS, FOUND_TRIBBS_SYS, 20, 2, 19, 1, 11, 12, 4, 7},
      {DOORSYS_DRWY, FOUND_DOOR_SYS, 5, 1, 0, 0, 0, 2, 0, 4},
      {DOORSYS_GAP, FOUND_DOOR_SYS, 31, 10, 0, 26, 4, 1, 15, 19}
   };
   tODTextRecord *r = (tODTextRecord *)launch->storage;
   tODCaller *info = &launch->info;
   unsigned i, skip = 0;
   int node;
   const char *port;
   DWORD_PTR n;
   char *out;
   launch->issue = "line count";
   if(info->format == DOORSYS_GAP)
   {
      if(strncmp(r->line[0], "COM", 3) || r->line[0][4] != ':')
         info->format = DOORSYS_DRWY;
      else
      {
         while(23 + skip < r->count && strchr(r->line[23 + skip], ','))
            ++skip;
      }
   }
   for(i = 0; i < DIM(layouts); ++i)
      if(layouts[i].format == info->format) break;
   if(i == DIM(layouts) || r->count < layouts[i].minimum + skip) return FALSE;
   launch->legacy = layouts[i].reader;
   info->name = r->line[layouts[i].name - 1];
   info->alias = layouts[i].alias ? r->line[layouts[i].alias - 1] : "";
   info->number = info->id = "";
   info->node = "";
   launch->issue = "caller name";
   if(!*info->name) return FALSE;
   if(layouts[i].number)
   {
      info->id = info->number = r->line[layouts[i].number - 1 + skip];
      launch->issue = "account number";
      if(!ODParseOpenHandle(info->number, &n)) return FALSE;
   }
   if(layouts[i].node)
   {
      info->node = r->line[layouts[i].node - 1];
      launch->issue = "node";
      if(!ODParseOpenHandle(info->node, &n) || n > 65535UL) return FALSE;
   }
   launch->issue = "security";
   if(layouts[i].level && !ODParseOpenHandle(r->line[layouts[i].level - 1], &n))
      return FALSE;
   launch->issue = "time";
   out = r->line[layouts[i].time - 1];
   if(info->format == CHAINTXT)
   {
      /* Validate the writer's padded seconds without changing the saved
       * field. Only DORINFO needs the scratch buffer for a joined name. */
      char *fraction;
      while(*out == ' ') ++out;
      strcpy(r->name, out);
      out = r->name;
      if(*out == '-')
      {
         ++out;
         if(*out == '+') return FALSE;
      }
      fraction = strchr(out, '.');
      if(fraction)
      {
         if(strcmp(fraction, ".00")) return FALSE;
         *fraction = 0;
      }
   }
   if(!ODParseOpenHandle(out, &n)) return FALSE;
   if(info->format == DORINFO1)
   {
      launch->issue = "system name";
      if(!*r->line[0]) return FALSE;
      out = r->name;
      strcpy(out, info->name);
      if(*r->line[7])
      {
         out += strlen(out);
         *out++ = ' ';
         strcpy(out, r->line[7]);
      }
      info->name = r->name;
      if(ODLaunchType(info->path) == DORINFO1)
      {
         node = ODLaunchNode(info->path);
         out = r->node;
         if(node >= 10) *out++ = (char)('0' + node / 10);
         *out++ = (char)('0' + node % 10);
         *out = 0;
         info->node = r->node;
      }
   }

   launch->issue = "connection";
   port = r->line[layouts[i].port - 1];
   info->endpoint = port;
   if(info->format == DOORSYS_GAP)
   {
      if(r->count >= 52 + skip)
      {
         info->format = DOORSYS_WILDCAT;
         info->alias = r->line[35 + skip];
      }
      if(!strncmp(port, "COM0:STDIO", 10))
      {
         info->connection = "stdio";
         return TRUE;
      }
      if(!strncmp(port, "COM0:HANDLE", 11) || !strncmp(port, "COM0:SOCKET", 11))
      {
         info->connection = port[5] == 'S' ? "socket" : "handle";
         info->endpoint = port + 11;
         return ODParseOpenHandle(info->endpoint, &n);
      }
   }
   if(info->format == DORINFO1 || info->format == CALLINFO || launch->legacy == FOUND_DOOR_SYS)
   {
      if(info->format == DOORSYS_DRWY)
      {
         if(!strcmp(port, "-1")) port = "0";
      }
      else
      {
         if(strncmp(port, "COM", 3)) return FALSE;
         port += 3;
      }
   }
   else
   {
      /* These three readers use atoi, unlike the single-digit COM fields.
       * Keep the original endpoint spelling for the application. */
      while(*port == '0' && port[1] >= '0' && port[1] <= '9') ++port;
   }
   if(*port < '0' || *port > '9') return FALSE;
   info->connection = *port == '0' ? "local" : "serial";
   return TRUE;
}

static INT ODLaunchType(const char *path)
{
   const char *name = path;
   INT type = ODLauncherFileType(path);
   if(type != NO_DOOR_FILE) return type;
#ifndef ODPLAT_NIX
   if(path[0] && path[1] == ':') name = path + 2;
#endif
   while(*path)
   {
      if(*path == '/'
#ifndef ODPLAT_NIX
         || *path == '\\'
#endif
         ) name = path + 1;
      ++path;
   }
   if(stricmp(name, "DOOR32.SYS") == 0) return DOOR32SYS;
   if(stricmp(name, "CHAIN.TXT") == 0) return CHAINTXT;
   if(stricmp(name, "DOOR.SYS") == 0) return DOORSYS_GAP;
   if(stricmp(name, "CALLINFO.BBS") == 0) return CALLINFO;
   if(stricmp(name, "TRIBBS.SYS") == 0) return TRIBBSSYS;
   if(stricmp(name, "SFDOORS.DAT") == 0) return SFDOORSDAT;
   if(stricmp(name, "SFMAIN.DAT") == 0) return SFDOORSDAT;
   if(stricmp(name, "SFFILE.DAT") == 0) return SFDOORSDAT;
   if(stricmp(name, "SFMESS.DAT") == 0) return SFDOORSDAT;
   if(stricmp(name, "SFSYSOP.DAT") == 0) return SFDOORSDAT;
   if(strlen(name) == 12 && !strnicmp(name, "DORINFO", 7))
      if(!stricmp(name + 8, ".DEF") && ODLaunchNode(name) >= 0)
         return DORINFO1;
   return NO_DOOR_FILE;
}

/* DOOR.SYS identifies the family. Only the contents select a layout. */
static BOOL ODLaunchMatch(INT type, INT format)
{
   if(format == NO_DOOR_FILE || format == type) return TRUE;
   if(type != DOORSYS_GAP) return FALSE;
   return format == DOORSYS_DRWY || format == DOORSYS_WILDCAT;
}

/* Selection is deterministic. Never pick a caller by enumeration order,
 * mtime, or the process environment. Rank Unix names before resolving any symlinks. */
static const char *ODFindLaunch(const char *dir, const INT *formats,
   WORD count, tODLaunch *launch)
{
   unsigned rank, best = count;
   tODCaller *info = &launch->info;
   size_t size = strlen(dir);
#ifdef ODPLAT_NIX
   DIR *handle;
   struct dirent *entry;
   int saved;
#else
   tODDirHandle handle;
   tODDirEntry entry;
#endif
   tODResult status;
   const char *error = "no matching drop file";
   const char *name;
   char *path;
   INT type;
   launch->failure = OD_DROP_IO;
   if(size > INT_MAX - 16) return "directory path length";
   size += 16;
   path = (char *)malloc(size);
   if(!path) return "allocation";
   launch->failure = OD_DROP_MISSING;
#ifdef ODPLAT_NIX
   handle = opendir(dir);
   if(handle) status = kODRCSuccess;
   else status = errno == ENOENT ? kODRCNoMatch : kODRCGeneralFailure;
#else
   strcpy(path, dir);
   path[size-16] = DIRSEP;
   strcpy(path+size-15,"*.*");
   status = ODDirOpen(path, DIR_ATTRIB_ARCH | DIR_ATTRIB_RDONLY, &handle);
#endif
#ifdef ODPLAT_WIN32
   /* FindFirstFile can report PATH_NOT_FOUND for a regular file. */
   if(status == kODRCNoMatch)
   {
      DWORD attributes = GetFileAttributesA(dir);
      if(attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY))
         status = kODRCGeneralFailure;
   }
#endif
   if(status == kODRCSuccess)
   {
      for(;;)
      {
#ifdef ODPLAT_NIX
         errno = 0;
         entry = readdir(handle);
         if(!entry)
         {
            status = errno ? kODRCGeneralFailure : kODRCEndOfFile;
            break;
         }
         name = entry->d_name;
#else
         status = ODDirRead(handle, &entry);
         if(status != kODRCSuccess) break;
         name = entry.szFileName;
#endif
         type = ODLaunchType(name);
         if(type == NO_DOOR_FILE) continue;
         for(rank = 0; rank < count; ++rank)
            if(ODLaunchMatch(type, formats[rank])) break;
         if(rank == count || rank > best) continue;
         if(rank == best)
         {
            launch->failure = OD_DROP_AMBIGUOUS;
            error = "ambiguous drop files";
            /* A higher preference may still appear later. */
            continue;
         }
         if(ODMakeFilename(path, dir, name, (INT)size) != kODRCSuccess)
         {
            launch->failure = OD_DROP_IO;
            error = "directory path length";
            break;
         }
         best = rank;
         info->format = type;
         error = NULL;
      }
      if(status != kODRCEndOfFile && status != kODRCSuccess)
      {
         launch->failure = OD_DROP_IO;
         error = "directory read";
      }
#ifdef ODPLAT_NIX
      saved = errno;
      closedir(handle);
      errno = saved;
#else
      ODDirClose(handle);
#endif
   }
   else if(status != kODRCNoMatch)
   {
      launch->failure = OD_DROP_IO;
      error = "directory open";
   }
   if(error) free(path);
   else
   {
      info->path = path;
      launch->expected = formats[best];
   }
   return error;
}

/* Keep original units and spellings, including zero, empty fields and
 * security roles. Inspecting a saved record never touches session state. */
ODAPIDEF BOOL ODCALL od_get_dropfile_source(const tODCaller *caller,
   tODDropSource *source)
{
   const tODLaunch *launch = (const tODLaunch *)caller;
   const tODTextRecord *r;
   const tDoorDrop *ini;
   char *const *bbs;
   tODDropSource s = {0};
   if(!caller || !source) return FALSE;
   s.ansi = s.avatar = s.rip = s.local_display = -1;
   r = (const tODTextRecord *)launch->storage;
   switch(caller->format)
   {
      case BBSDEVDRP:
         bbs = launch->bbs.line;
         s.columns = bbs[5];
         s.rows = bbs[6];
         s.ansi = bbs[7][0] == 'Y';
         s.rip = bbs[8][0] == 'Y';
         s.deadline = bbs[10];
         s.bbs_name = bbs[14];
         s.security = bbs[16];
         s.local_display = bbs[18][0] == 'Y';
         break;
      case DOORDROPINI:
         ini = (const tDoorDrop *)launch->storage;
         s.bbs_name = ini->value[SystemName];
         if(ini->seen[Location]) s.location = ini->value[Location];
         if(ini->seen[Level]) s.security = ini->value[Level];
         if(ini->seen[Rate]) s.baud = ini->value[Rate];
         if(ini->seen[Port]) s.port = ini->value[Port];
         if(ini->seen[TimeLeft]) s.seconds = ini->value[TimeLeft];
         if(ini->seen[Columns]) s.columns = ini->value[Columns];
         if(ini->seen[Rows]) s.rows = ini->value[Rows];
         if(ini->seen[Display]) s.local_display = ini->number[Display] != 0;
         if(ini->seen[Terminal])
         {
            s.avatar = !strcmp(ini->value[Terminal], "avatar");
            s.ansi = s.avatar || !strcmp(ini->value[Terminal], "ansi");
            s.rip = !strcmp(ini->value[Terminal], "ansi") && *ini->value[Rip];
         }
         break;
      case DOOR32SYS:
         s.baud = r->line[2];
         s.security = r->line[7];
         s.minutes = r->line[8];
         s.ansi = r->value[9] != 0;
         s.avatar = r->value[9] == 2;
         s.rip = r->value[9] == 3;
         break;
      case DORINFO1:
         s.bbs_name = r->line[0];
         s.port = r->line[3];
         s.baud = r->line[4];
         s.location = r->line[8];
         s.ansi = r->line[9][0] != '0';
         s.security = r->line[10];
         s.minutes = r->line[11];
         break;
      case CHAINTXT:
         s.columns = r->line[8];
         s.rows = r->line[9];
         s.security = r->line[10];
         s.ansi = atoi(r->line[13]) != 0;
         s.seconds = r->line[15];
         s.baud = r->line[19];
         s.port = r->line[20];
         break;
      case SFDOORSDAT:
         s.baud = r->line[4];
         s.port = r->line[5];
         s.minutes = r->line[6];
         s.ansi = r->line[9][0] == 'T' || r->line[9][0] == 't';
         s.security = r->line[10];
         s.location = r->line[31];
         if(r->count >= 34)
            s.rip = r->line[33][0] == 'T' || r->line[33][0] == 't';
         break;
      case CALLINFO:
         s.location = r->line[2];
         s.security = r->line[3];
         s.minutes = r->line[4];
         s.ansi = r->line[5][0] != 'M';
         s.rows = r->line[22];
         s.port = r->line[28];
         s.baud = r->line[30];
         break;
      case TRIBBSSYS:
         s.security = r->line[3];
         s.ansi = r->line[5][0] == 'Y';
         s.minutes = r->line[6];
         s.location = r->line[8];
         s.port = r->line[11];
         s.baud = r->line[12];
         s.locked_baud = r->line[13];
         s.bbs_name = r->line[16];
         s.rip = r->line[19][0] == 'Y';
         break;
      case DOORSYS_DRWY:
         s.port = r->line[1];
         s.baud = r->line[2];
         s.minutes = r->line[3];
         s.ansi = r->line[4][0] == 'G';
         break;
      case DOORSYS_GAP:
      case DOORSYS_WILDCAT:
         s.port = r->line[0];
         s.baud = r->line[1];
         s.locked_baud = r->line[4];
         s.location = r->line[10];
         s.security = r->line[14];
         s.seconds = r->line[17];
         s.minutes = r->line[18];
         s.rip = !stricmp(r->line[19], "RIP");
         s.ansi = s.rip || r->line[19][0] == 'G' || r->line[19][0] == 'g';
         s.rows = r->line[20];
         break;
      default:
         return FALSE;
   }
   *source = s;
   return TRUE;
}

/* Project the inspected values only. A COM port is not an inherited
 * descriptor. Local DOOR32 endpoints can contain arbitrary placeholders. */
ODAPIDEF BOOL ODCALL od_get_dropfile_transport(const tODCaller *caller,
   tODTransport *transport)
{
   static const char * const names[] = {
      "", "local", "stdio", "serial", "winserial", "socket", "telnet",
      "handle", "uart", "fossil"
   };
   tODTransport result = {0};
   tODDropSource source;
   const char *p;
   DWORD n = 0;
   INT i;

   if(!caller || !transport) return FALSE;
   if(!od_get_dropfile_source(caller, &source)) return FALSE;
   for(i = 1; i < (INT)DIM(names); ++i)
   {
      if(!strcmp(caller->connection, names[i]))
      {
         result.method = i;
         break;
      }
   }
   if(result.method == OD_TRANSPORT_WINSERIAL ||
      result.method == OD_TRANSPORT_SOCKET ||
      result.method == OD_TRANSPORT_TELNET ||
      result.method == OD_TRANSPORT_HANDLE ||
      (result.method == OD_TRANSPORT_SERIAL &&
       (caller->format == DOOR32SYS || caller->format == DOORDROPINI ||
        caller->format == BBSDEVDRP)))
      result.has_handle = ODParseOpenHandle(caller->endpoint, &result.handle);

   /* Some legacy rate fields are padded or include line settings. Only
    * project a complete decimal field, leaving other spellings available. */
   p = source.baud;
   if(p)
   {
      while(*p == ' ' || *p == '\t') ++p;
      if(*p >= '0' && *p <= '9')
      {
         do
         {
            DWORD digit = *p - '0';
            if(n > (0xffffffffUL - digit) / 10) break;
            n = 10*n + digit;
            ++p;
         } while(*p >= '0' && *p <= '9');
         while(*p == ' ' || *p == '\t') ++p;
         if(!*p)
         {
            result.baud = n;
            result.has_baud = TRUE;
         }
      }
   }
   *transport = result;
   return TRUE;
}

ODAPIDEF void ODCALL od_free_dropfile(const tODCaller *caller)
{
   tODLaunch *launch = (tODLaunch *)caller;
   if(!launch) return;
   free(launch->storage);
   free((char *)caller->path);
   free(launch);
}

ODAPIDEF const char * ODCALL od_inspect_dropfile(const char *path,
   INT format, const tODCaller **result)
{
   return od_inspect_dropfile_ex(path, OD_DROP_DETECT, &format, 1, result, NULL);
}

ODAPIDEF const char * ODCALL od_inspect_dropfile_ex(const char *path, INT mode,
   const INT *formats, WORD count, const tODCaller **result, INT *category)
{
   return od_inspect_dropfile_detailed(path,mode,formats,count,result,category,NULL,0,NULL);
}

ODAPIDEF const char * ODCALL od_inspect_dropfile_detailed(const char *path, INT mode,
   const INT *formats, WORD count, const tODCaller **result, INT *category,
   char *failed, size_t capacity, INT *reason)
{
   int saved;
   INT unused, format;
   tODLaunch *launch;
   INT type;
   FILE *file;
   const char *error;
   char *copy;
   BOOL valid = FALSE;
   BOOL selected = FALSE;
   BOOL allowBlankAccount = (mode & OD_DROP_ALLOW_BLANK_ACCOUNT) != 0;
   if(failed && capacity) *failed = 0;
   if(reason) *reason = 0;
   mode &= ~OD_DROP_ALLOW_BLANK_ACCOUNT;
   if(!category) category = &unused;
   *category = OD_DROP_INVALID;
   if(!result) return "result";
   *result = NULL;
   if(!path || !*path) return "path";
   if(!formats || !count) return "formats";
   format = formats[0];
   if(mode == OD_DROP_SEARCH) type = NO_DOOR_FILE;
   else
   {
      if(count != 1) return "format count";
      if(mode == OD_DROP_READ)
      {
         if(format == NO_DOOR_FILE) return "format";
         type = format;
         if(type == DOORSYS_DRWY || type == DOORSYS_WILDCAT) type = DOORSYS_GAP;
      }
      else if(mode == OD_DROP_DETECT)
      {
         type = ODLaunchType(path);
         if(type != NO_DOOR_FILE && !ODLaunchMatch(type, format))
         {
            *category = OD_DROP_MISMATCH;
            return "unexpected format";
         }
      }
      else return "mode";
   }

   *category = OD_DROP_IO;
   errno = 0;
   launch = (tODLaunch *)calloc(1, sizeof(*launch));
   if(!launch)
   {
      if(reason) *reason = errno;
      return "allocation";
   }
   launch->issue = "allocation";
   launch->failure = OD_DROP_IO;
   if(type == NO_DOOR_FILE)
   {
      error = ODFindLaunch(path, formats, count, launch);
      if(error)
      {
         launch->issue = error;
         goto failed;
      }
      selected = TRUE;
      type = launch->info.format;
      format = launch->expected;
      launch->failure = OD_DROP_IO;
      copy = (char *)launch->info.path;
      path = copy;
   }
   else
   {
      copy = (char *)malloc(strlen(path) + 1);
      if(!copy) goto failed;
      launch->info.path = strcpy(copy, path);
      launch->info.format = type;
   }
   if(type == BBSDEVDRP)
   {
      launch->issue = "BBSDEV.DRP open";
      valid = ODInitReadBBSDevDropFile(path, launch);
   }
   else if(type == DOORDROPINI)
   {
      launch->issue = "DOORDROP.INI fields";
      valid = ODInitReadDoorDrop(copy, launch);
   }
   else
   {
      launch->storage = calloc(1, sizeof(tODTextRecord));
      if(!launch->storage) goto failed;
      launch->issue = "open";
      file = fopen(path, "rb");
      if(!file)
      {
         if(errno == ENOENT) launch->failure = OD_DROP_MISSING;
         goto failed;
      }
      launch->issue = "physical lines";
      valid = ODLaunchLines(file, (tODTextRecord *)launch->storage);
      saved = errno;
      launch->failure = ferror(file) ? OD_DROP_IO : OD_DROP_INVALID;
      fclose(file);
      errno = saved;
      if(valid)
      {
         if(type == DOOR32SYS) valid = ODLaunchDoor32(launch, allowBlankAccount);
         else valid = ODDescribeLegacy(launch);
      }
      if(valid && format != NO_DOOR_FILE && format != launch->info.format)
      {
         /* The first requested DOOR.SYS layout ranks the filename. Its
          * contents may identify a different layout in the same list. */
         WORD j;
         for(j = 0; j < count; ++j)
            if(formats[j] == launch->info.format || formats[j] == NO_DOOR_FILE)
               break;
         if(j == count)
         {
            launch->failure = OD_DROP_MISMATCH;
            launch->issue = "unexpected format";
            goto failed;
         }
      }
   }
   if(valid)
   {
      *category = OD_DROP_OK;
      *result = &launch->info;
      return NULL;
   }
failed:
   saved = errno;
   /* A dangling or vanished winning entry must stop fallback. */
   *category = selected && launch->failure == OD_DROP_MISSING
      ? OD_DROP_IO : launch->failure;
   if(failed && capacity > strlen(path)) strcpy(failed, path);
   if(reason && (*category == OD_DROP_IO || *category == OD_DROP_MISSING))
      *reason = saved;
   error = launch->issue;
   od_free_dropfile(&launch->info);
   errno = saved;
   return error;
}

/* Wildcat 3.x and 4.x use different companions to the same DOOR.SYS.
 * Share the field order between the reader and writer. WC_COPY fields
 * come from the file as it stands when the door returns to the BBS. */
tODWildcat odWildcat;
enum {
   WC_COPY, WC_BBS, WC_CALLER, WC_RATE, WC_GRAPHICS, WC_MNP, WC_TIME,
   WC_BANKED, WC_AREA, WC_MENU, WC_DOOR, WC_ALIAS, WC_HANGUP,
   WC_DOWNLOADS, WC_DOWNK
};
static const BYTE userInfoFields[] = {
   WC_CALLER, WC_RATE, WC_COPY, WC_GRAPHICS, WC_MNP, WC_COPY,
   WC_COPY, WC_TIME, WC_COPY, WC_AREA, WC_COPY, WC_COPY,
   WC_COPY, WC_COPY, WC_ALIAS, WC_HANGUP, WC_DOWNLOADS, WC_DOWNK
};
static const BYTE sysInfoFields[] = {
   WC_BBS, WC_RATE, WC_COPY, WC_GRAPHICS, WC_MNP, WC_TIME,
   WC_BANKED, WC_COPY, WC_COPY, WC_COPY, WC_AREA, WC_MENU,
   WC_DOOR, WC_HANGUP, WC_COPY, WC_COPY, WC_COPY, WC_COPY,
   WC_COPY /* Optional trailing field in the 19-line variant. */
};

/* ODBuildDropPath bounds the primary path by INT_MAX. */
static char *ODWildcatPath(const char *name)
{
   size_t length = strlen(szDropFilePath);
   char *path;
   while(length)
   {
      char ch = szDropFilePath[length - 1];
      if(ch == '/') break;
#ifndef ODPLAT_NIX
      if(ch == '\\' || ch == ':') break;
#endif
      --length;
   }
   path = (char *)malloc(length + strlen(name) + 1);
   if(path)
   {
      memcpy(path, szDropFilePath, length);
      strcpy(path + length, name);
   }
   return path;
}

/* Emulate bounded DOS text reads on all hosts, including a physical
 * line split between two fields. A copied field retains its terminator
 * only if one was read. The caller provides room for CRLF and NUL. */
static BOOL ODWildcatLine(FILE *file, char *line, INT limit, BOOL copy)
{
   INT count = 0;
   while(count < limit)
   {
      int ch = fgetc(file);
      if(ch == EOF || ch == 26)
      {
         if(ch == 26) ungetc(ch, file);
         if(!count || ferror(file)) return FALSE;
         break;
      }
      if(ch == '\r')
      {
         int next = fgetc(file);
         if(next == '\n') ch = '\n';
         else if(next != EOF) ungetc(next, file);
      }
      if(ch == '\n')
      {
         if(copy)
         {
            line[count++] = '\r';
            line[count++] = '\n';
         }
         break;
      }
      line[count++] = (char)ch;
   }
   line[count] = 0;
   return TRUE;
}

/* Accumulate modulo 2^32, even when the host long has another width. */
static DWORD ODWildcatNumber(const char *p)
{
   DWORD value = 0;
   BOOL negative;
   while(*p == ' ' || (*p >= '\t' && *p <= '\r')) ++p;
   negative = *p == '-';
   if(negative || *p == '+') ++p;
   while(*p >= '0' && *p <= '9')
      value = value * 10U + (*p++ - '0');
   return negative ? 0U - value : value;
}

void ODReadWildcat(void)
{
   static const char *const names[] = {
      "SYSINFO.DAT",
#ifdef ODPLAT_NIX
      "sysinfo.dat",
#endif
      "USERINFO.DAT",
#ifdef ODPLAT_NIX
      "userinfo.dat",
#endif
   };
   FILE *file;
   char line[128];
   INT i;
   const BYTE *fields;

   /* Wildcat 4 can generate a compatibility USERINFO.DAT. Never fall
    * through to it after opening SYSINFO.DAT, even on a format error. */
   for(i = 0; i < (INT)DIM(names); ++i)
   {
      odWildcat.path = ODWildcatPath(names[i]);
      if(!odWildcat.path) return;
      file = fopen(odWildcat.path, "rb");
      if(file) break;
      free(odWildcat.path);
      odWildcat.path = NULL;
   }
   if(!odWildcat.path) return;
   odWildcat.userInfo = i >= (INT)DIM(names) / 2;
   fields = odWildcat.userInfo ? userInfoFields : sysInfoFields;

   /* Apply fields as they arrive. A malformed suffix does not undo
    * previously decoded data, but must never enable replacement. */
   for(i = 0; i < 18; ++i)
   {
      if(!ODWildcatLine(file, line, fields[i] == WC_BBS ? 38 : 126, FALSE))
         goto invalid;
      switch(fields[i])
      {
         case WC_BBS: strcpy(od_control.system_name, line); break;
         case WC_CALLER:
            if(strlen(line) >= sizeof(od_control.user_name)) goto invalid;
            strcpy(od_control.user_name, line);
            break;
         case WC_ALIAS:
            if(strlen(line) >= sizeof(od_control.user_handle)) goto invalid;
            strcpy(od_control.user_handle, line);
            break;
         case WC_RATE:
            odWildcat.rate = ODWildcatNumber(line);
            od_control.baud = odWildcat.rate;
            if(!od_control.baud) od_control.od_force_local = TRUE;
            break;
         case WC_GRAPHICS:
            if(line[0] != 'N' && line[0] != 'Y'
               && (odWildcat.userInfo || line[0] != 'R'))
               goto invalid;
            od_control.user_ansi = line[0] != 'N';
            od_control.user_rip = line[0] == 'R';
            break;
         case WC_MNP: od_control.user_error_free = line[0] == 'Y'; break;
         case WC_TIME: od_control.user_timelimit = (INT16)ODWildcatNumber(line); break;
         case WC_BANKED: odWildcat.banked = (INT16)ODWildcatNumber(line); break;
         case WC_AREA: od_control.user_msg_area = (WORD)ODWildcatNumber(line); break;
         case WC_MENU: odWildcat.menu = (INT16)ODWildcatNumber(line); break;
         case WC_DOOR: odWildcat.door = (INT16)ODWildcatNumber(line); break;
         case WC_DOWNLOADS: od_control.user_downloads = ODWildcatNumber(line); break;
         case WC_DOWNK: od_control.user_downk = ODWildcatNumber(line); break;
      }
   }
   if(!odWildcat.userInfo)
   {
      if(ODWildcatLine(file, line, 126, FALSE)) ++i;
      else if(ferror(file)) goto invalid;
   }
   odWildcat.lines = (BYTE)i;
   fclose(file);
   return;

invalid:
   fclose(file);
   ODInitError(odWildcat.userInfo ? "Error:  Invalid format parsing USERINFO.DAT!" :
      "Error:  Invalid format parsing SYSINFO.DAT!");
}

/* Reopen and consume even regenerated fields to detect truncation.
 * Wildcat charges the elapsed time when it resumes. */
static BOOL ODWildcatCopy(FILE *input, FILE *output, BOOL hangup, time_t end)
{
   char line[128];
   INT i;
   const BYTE *fields = odWildcat.userInfo ? userInfoFields : sysInfoFields;
   long elapsed = (long)(difftime(end, nStartupUnixTime) / 60.0);
   for(i = 0; i < odWildcat.lines; ++i)
   {
      if(!ODWildcatLine(input, line, 126, TRUE)) return FALSE;
      switch(fields[i])
      {
         case WC_BBS: sprintf(line, "%s\r\n", od_control.system_name); break;
         case WC_CALLER: sprintf(line, "%s\r\n", od_control.user_name); break;
         case WC_ALIAS: sprintf(line, "%s\r\n", od_control.user_handle); break;
         case WC_RATE:
            if(odWildcat.rate) sprintf(line, "%lu\r\n", (unsigned long)odWildcat.rate);
            else strcpy(line, "LOCAL\r\n");
            break;
         case WC_GRAPHICS:
            sprintf(line, "%c\r\n", !odWildcat.userInfo && od_control.user_rip ? 'R' :
               (od_control.user_ansi ? 'Y' : 'N'));
            break;
         case WC_MNP: sprintf(line, "%c\r\n", od_control.user_error_free ? 'Y' : 'N'); break;
         case WC_TIME:
            sprintf(line, "%d\r\n", (int)(INT16)(od_control.user_timelimit + elapsed));
            break;
         case WC_BANKED: sprintf(line, "%d\r\n", (int)odWildcat.banked); break;
         case WC_AREA: sprintf(line, "%d\r\n", (int)(INT16)od_control.user_msg_area); break;
         case WC_MENU: sprintf(line, "%d\r\n", (int)odWildcat.menu); break;
         case WC_DOOR: sprintf(line, "%d\r\n", (int)odWildcat.door); break;
         case WC_HANGUP: sprintf(line, "%c\r\n", hangup ? 'Y' : 'N'); break;
         case WC_DOWNLOADS: sprintf(line, "%lu\r\n", (unsigned long)od_control.user_downloads); break;
         case WC_DOWNK: sprintf(line, "%lu\r\n", (unsigned long)od_control.user_downk); break;
      }
      if(fputs(line, output) == EOF) return FALSE;
   }
   return TRUE;
}

void ODWriteWildcat(BOOL hangup, time_t end)
{
   FILE *input, *output;
   BOOL ok;
   char *temp = ODWildcatPath(odWildcat.userInfo ? "USERINFO.NEW" : "SYSINFO.NEW");
   if(!temp)
   {
      od_control.od_error = ERR_MEMORY;
      return;
   }
   input = fopen(odWildcat.path, "rb");
   if(!input) goto open_error;
#if defined(ODPLAT_DOS) || defined(ODPLAT_DOS32)
   output = fopen(temp, "wb");
#else
   output = fopen(temp, "wbx");
#endif
   if(!output)
   {
      fclose(input);
      goto open_error;
   }
   ok = ODWildcatCopy(input, output, hangup, end);
   if(fclose(input)) ok = FALSE;
   if(fclose(output)) ok = FALSE;

   /* Use a single replacement where supported. DOS rename requires
    * removing the destination first. */
#ifdef ODPLAT_WIN32
   if(ok) ok = MoveFileExA(temp, odWildcat.path, MOVEFILE_REPLACE_EXISTING);
#else
#ifndef ODPLAT_NIX
   if(ok) ok = remove(odWildcat.path) == 0;
#endif
   if(ok) ok = rename(temp, odWildcat.path) == 0;
#endif
   if(!ok)
   {
      remove(temp);
      od_control.od_error = ERR_GENERALFAILURE;
   }
   free(temp);
   return;

open_error:
   free(temp);
   od_control.od_error = ERR_FILEOPEN;
}
