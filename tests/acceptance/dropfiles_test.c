#include <errno.h>
#include <stdlib.h>

#include "test_support.h"
#ifdef ODPLAT_NIX
#include <sys/stat.h>
#include <unistd.h>
#endif

static const char *DetectCaller(const char *path, INT format, const tODCaller **record)
{
   return od_inspect_dropfile(path, OD_DROP_DETECT, &format, 1, record,
      NULL, NULL, 0, NULL);
}

static int WriteLines(const char *name, const char *const *lines, size_t count)
{
   FILE *file;
   size_t index;
   file = fopen(name, "w");
   if(file == NULL)
      return(0);
   for(index = 0; index < count; ++index)
      if(fprintf(file, "%s\n", lines[index]) < 0)
      {
         fclose(file);
         return(0);
      }
   return(fclose(file) == 0);
}

static char padded[255];
static int inspect, doorway_marker, extended, negative;

static int RunDropFile(const char *name, BYTE type, const char *user,
   BOOL eight_bit)
{
   memset(&od_control, 0, sizeof(od_control));
   strncpy(od_control.info_path, name, sizeof(od_control.info_path) - 1);
   od_control.od_disable = DIS_NAME_PROMPT | DIS_CARRIERDETECT |
      DIS_TIMEOUT | DIS_BPS_SETTING | DIS_LOCAL_INPUT;
   od_control.od_silent_mode = TRUE;
   od_control.od_nocopyright = TRUE;
   od_control.od_noexit = TRUE;
   od_control.od_errorlevel[ERRORLEVEL_CRITICAL] = 97;
   fprintf(stderr, "%s: initializing\n", name);
   if(inspect && (type == DOORSYS_GAP || type == DOORSYS_WILDCAT))
   {
      INT order[2] = {DOORSYS_GAP, DOORSYS_WILDCAT};
      const tODCaller *picked;
      int i;
      for(i = 0; i < 2; ++i)
      {
         if(od_inspect_dropfile(".", OD_DROP_SEARCH, order, 2, &picked, NULL, NULL, 0, NULL))
            return 0;
         if(picked->format != type) return 0;
         od_free_dropfile(picked);
         order[0] = DOORSYS_WILDCAT;
         order[1] = DOORSYS_GAP;
      }
   }
   if(od_check_wildcat(NULL,name,TRUE,NULL,0,NULL) != OD_DROP_OK) return 0;
   if(inspect)
   {
      const tODCaller *record;
      const char *issue = DetectCaller(name, type, &record);
      if(issue)
      {
         fprintf(stderr, "%s: inspection failed on %s\n", name, issue);
         return 0;
      }
      if(record->format != type || strcmp(record->name, user) ||
         (type == DOORSYS_DRWY && strcmp(record->connection, "local")) ||
         (type == DOORSYS_WILDCAT && strcmp(record->alias, "Fixture Alias")) ||
         (type == DOOR32SYS && remove(name)))
         return 0;
      od_init_from(record);
      od_free_dropfile(record);
   }
   else od_init();
   fprintf(stderr, "%s: initialized\n", name);
   if(od_control.od_info_type != type ||
      od_get_user_8bit() != eight_bit ||
      (user != NULL && strcmp(od_control.user_name, user) != 0))
   {
      fprintf(stderr,
         "%s: expected type %u/user %s/8-bit %u, got %u/%s/%u\n", name,
         (unsigned)type, user == NULL ? "(not checked)" : user,
         (unsigned)eight_bit,
         (unsigned)od_control.od_info_type,
         od_control.user_name, (unsigned)od_get_user_8bit());
      od_exit(0, FALSE);
      return(0);
   }
   if(!od_local_stdio_compatible(NULL,TRUE)) return 0;
   if(*padded)
   {
      const char *account;
      BOOL keyed;
      if(od_get_launch_info(NULL,NULL,&account, NULL) != type ||
         od_get_launch_info(NULL,NULL,NULL,&keyed) != type || keyed ||
         strcmp(account,padded) || od_control.user_num != 17)
      {
         fprintf(stderr,"padded 17 became %u\n",od_control.user_num);
         return 0;
      }
   }
   if(type == DOORSYS_WILDCAT && (strcmp(od_control.user_handle,"Fixture Alias") ||
      strcmp(od_control.sysop_name,"Test Sysop") ||
      strcmp(od_control.user_comment,"Fixture comment") ||
      od_control.user_messages != 9 || od_control.user_downk != 200 ||
      od_control.user_upk != 100)) return 0;
   if(type == DOORSYS_DRWY)
   {
      if(od_control.port != -1) return 0;
#ifdef ODPLAT_NIX
      if(!od_control.od_force_local) return 0;
#endif
   }
   if(type == CHAINTXT && !negative && inspect) ++od_control.user_timelimit;
   if(od_control.od_extended_info)
      od_control.system_calls++;
   fprintf(stderr, "%s: shutting down\n", name);
   od_exit(0, FALSE);
   if(type == DOORSYS_DRWY)
   {
      const tODCaller *written;
      if(DetectCaller(name, type, &written)) return 0;
      if(strcmp(written->connection, "local") ||
         (doorway_marker && strcmp(written->endpoint, "-1"))) return 0;
      od_free_dropfile(written);
   }
   if(type == CHAINTXT)
   {
      const tODCaller *written;
      tODDropSource source;
      const char *issue = DetectCaller(name, type, &written);
      if(issue)
      {
         fprintf(stderr, "%s: reinspection failed on %s\n", name, issue);
         return 0;
      }
      if(!od_get_dropfile_source(written, &source) || !source.seconds ||
         strcmp(source.seconds, negative ? "    -180.00" : inspect ? "    2820.78" : "   2760.78")) return 0;
      od_free_dropfile(written);
   }
   if(type == TRIBBSSYS || type == CHAINTXT || type == SFDOORSDAT ||
      type == DOORSYS_GAP || type == DOORSYS_WILDCAT)
   {
      const tODCaller *written;
      const char *expected = *padded ? padded : type == TRIBBSSYS ? "65536" :
         type == CHAINTXT ? "00017" : "65578";
      if(DetectCaller(name, type, &written)) return 0;
      if(strcmp(written->number, expected))
      {
         fprintf(stderr, "%s: account %s became %s\n", name, expected, written->number);
         return 0;
      }
      od_free_dropfile(written);
   }
   fprintf(stderr, "%s: shut down\n", name);
   return(1);
}

#ifdef ODPLAT_NIX
static int TestLocalBBSDev(void)
{
   static const char *const lines[] = {
      "1.0", "local", "", "Fixture Caller", "fixture-user", "80", "25",
      "Y", "N", "1.332", "", "IBM437", "en-US", "Fixture BBS",
      "Test Board", "Test Sysop", "90", "1", "Y"
   };
   /* The launcher supplies BBSDEV_DRP and disables the local display.
    * Unix records a file rate of one but opens no communications port. */
   int result;
   if(!WriteLines("bbsdev.drp", lines, sizeof(lines) / sizeof(lines[0])))
      return(0);
   result = RunDropFile("bbsdev.drp", BBSDEVDRP, "Fixture Caller", TRUE);
   remove("bbsdev.drp");
   return(result);
}
#endif

static int TestDorinfo(void)
{
   static const char *const lines[] = {
      "Acceptance BBS", "Test", "Sysop", "COM0", "38400", "8N1",
      "Fixture", "Caller", "Test Lab", "1", "42", "60"
   };
   return(WriteLines("dorinfo1.def", lines, sizeof(lines) / sizeof(lines[0])) &&
      RunDropFile("dorinfo1.def", DORINFO1, "Fixture Caller", TRUE));
}

static int TestChain(void)
{
   const char *lines[] = {
      "00017", "Fixture Alias", "Fixture Caller", "N0CALL", "unused", "M",
      "unused", "01/01/80", "100", "30", "42", "0", "0", "1", "0",
      "   2760.78", "unused", "unused", "unused", "KB", "0", "unused",
      "secret", "unused", "unused", "unused", "unused", "unused", "unused",
      "N,8,1"
   };
   FILE *file;
   char line[256];
   int i;
   if(negative) lines[15] = "    -180.00";
   if(!WriteLines("chain.txt", lines, sizeof(lines) / sizeof(lines[0])) ||
      !RunDropFile("chain.txt", CHAINTXT, "Fixture Caller", TRUE)) return 0;
   file = fopen("chain.txt", "r");
   if(!file) return 0;
   for(i = 0; i < 8; ++i)
      if(!fgets(line, sizeof(line), file)) { fclose(file); return 0; }
   fclose(file);
   line[strcspn(line, "\r\n")] = 0;
   return !strcmp(line, "01/01/80");
}

static int TestSfdoors(void)
{
   static const char *const lines[] = {
      "65578", "Fixture Caller", "secret", "unused", "0", "0", "60",
      "unused", "unused", "TRUE", "42", "3", "4", "unused", "754",
      "unused", "TRUE", "unused", "unused", "unused", "TRUE", "11",
      "12", "3", "unused", "unused", "unused", "13", "14", "15",
      "555-1212", "Test Lab", "unused", "TRUE", "FALSE", "unused",
      "4", "1016", "unused"
   };
   return(WriteLines("sfdoors.dat", lines, sizeof(lines) / sizeof(lines[0])) &&
      RunDropFile("sfdoors.dat", SFDOORSDAT, "Fixture Caller", FALSE));
}

static int TestDoorway(void)
{
   static const char *const lines[] = {
      "Fixture Caller", "0", "0", "60", "G"
   };
   return(WriteLines("door.sys", lines, sizeof(lines) / sizeof(lines[0])) &&
      RunDropFile("door.sys", DOORSYS_DRWY, "Fixture Caller", FALSE));
}

static int TestDoorwayLocal(void)
{
   static const char *const lines[] = {
      "Fixture Caller", "-1", "0", "60", "G"
   };
   return(WriteLines("door.sys", lines, sizeof(lines) / sizeof(lines[0])) &&
      RunDropFile("door.sys", DOORSYS_DRWY, "Fixture Caller", FALSE));
}

static void FillGap(const char **lines, size_t count)
{
   size_t index;
   for(index = 0; index < count; ++index)
      lines[index] = "0";
   lines[0] = "COM0:STDIO";
   lines[1] = "0";
   lines[2] = "8N1";
   lines[3] = "3";
   lines[4] = "N";
   lines[9] = "Fixture Caller";
   lines[10] = "Test Lab";
   lines[11] = "555-1212";
   lines[12] = "555-1213";
   lines[13] = "secret";
   lines[14] = "42";
   lines[18] = "60";
   lines[19] = "GR";
   lines[20] = "30";
   lines[23] = "plain protocol";
   lines[24] = "01-02-24";
   lines[25] = *padded ? padded : "65578";
}

static int TestOccupiedStage(void)
{
   const char *primary[52];
   const char *marker[] = {"occupied"};
   FILE *file;
   char data[20];
   INT issue, reason;
   FillGap(primary, 52);
   if(!WriteLines("door.sys",primary,52) ||
      !WriteLines("door.sys.od-new",marker,1)) return 0;
   ODTestConfigureLocal();
   od_control.od_force_local = FALSE;
   od_control.od_disable &= ~DIS_INFOFILE;
   strcpy(od_control.info_path,"door.sys");
   od_init();
   ++od_control.user_timelimit;
   od_exit(0,FALSE);
   if(od_get_writeback_info(NULL,&issue,&reason) <= 0 ||
      issue != OD_WRITEBACK_IO || reason != EEXIST) return 0;
   file = fopen("door.sys.od-new","r");
   if(!file) return 0;
   if(!fgets(data,sizeof(data),file)) data[0] = 0;
   fclose(file);
   return !strcmp(data,"occupied\n");
}

static int TestSysInfo(void)
{
   const char *primary[52];
   static const char *const extra[] = {
      "My Station", "LOCAL", "03", "No", "Yes", "027", "0014", "08",
      " 9 ", "010", "0091", "65535", "-2", "Y", "", "016", "017", "018"
   };
   static const char expected[] =
      "My Station\nLOCAL\n03\nNo\nYes\n28\n0014\n08\n 9 \n010\n"
      "0091\n65535\n-2\nY\n\n016\n017\n018\n";
   FILE *file;
   char data[sizeof(expected)];
   size_t count;
   FillGap(primary, 52);
   if(!WriteLines("door.sys", primary, 52) || !WriteLines("SYSINFO.DAT", extra, 18))
      return 0;
   ODTestConfigureLocal();
   od_control.od_force_local = FALSE;
   od_control.od_disable &= ~DIS_INFOFILE;
   strcpy(od_control.info_path, "door.sys");
   od_control.od_maxtime = 20;
   od_init();
   if(!ODTestCheck(od_control.od_info_type == DOORSYS_WILDCAT && !od_control.od_extended_info
         && !strcmp(od_control.user_name, "Fixture Caller") && od_control.user_security == 42
         && !strcmp(od_control.system_name, "My Station") && !od_control.user_ansi
         && od_control.user_error_free && od_control.user_msg_area == 91
         && od_control.user_timelimit == 20 && od_control.od_maxtime_deduction == 7,
         __FILE__, __LINE__, "combined DOOR.SYS and SYSINFO caller"))
      return 0;
   ++od_control.user_timelimit;
   od_exit(5, FALSE);
   file = fopen("SYSINFO.DAT", "r");
   if(!file) return 0;
   count = fread(data, 1, sizeof(data), file);
   fclose(file);
   ODTestCheck(count == sizeof(expected) - 1, __FILE__, __LINE__, "18-line SYSINFO replacement");
   return count == sizeof(expected) - 1 && !memcmp(data, expected, count);
}

static int TestUserInfo(void)
{
   const char *primary[52];
   static const char *const extra[] = {
      "Fixture Caller", "LOCAL", "8", "N", "Y", "14:22 02/22/91", "14:28 02/22/91",
      "27", "N", "11", "2", "NEWUSER", "60", "1", "TheBoss", "N", "15", "70000"
   };
   static const char expected[] =
      "Fixture Caller\nLOCAL\n8\nN\nY\n14:22 02/22/91\n14:28 02/22/91\n"
      "28\nN\n12\n2\nNEWUSER\n60\n1\nUpdated\nY\n16\n70001\n";
   FILE *file;
   char data[sizeof(expected)];
   size_t count;
   FillGap(primary, 52);
   if(!WriteLines("door.sys", primary, 52) || !WriteLines("USERINFO.DAT", extra, 18))
      return 0;
   ODTestConfigureLocal();
   od_control.od_force_local = FALSE;
   od_control.od_disable &= ~DIS_INFOFILE;
   strcpy(od_control.info_path, "door.sys");
   od_init();
   if(!ODTestCheck(od_control.od_info_type == DOORSYS_WILDCAT && !od_control.od_extended_info
         && !strcmp(od_control.user_name, "Fixture Caller") && od_control.user_security == 42
         && !strcmp(od_control.user_handle, "TheBoss") && !od_control.user_ansi
         && od_control.user_error_free && od_control.user_msg_area == 11
         && od_control.user_timelimit == 27 && od_control.user_downloads == 15
         && od_control.user_downk == 70000UL,
         __FILE__, __LINE__, "combined DOOR.SYS and USERINFO caller"))
      return 0;
   ++od_control.user_timelimit;
   ++od_control.user_msg_area;
   ++od_control.user_downloads;
   ++od_control.user_downk;
   strcpy(od_control.user_handle, "Updated");
   od_exit(2, TRUE);
   file = fopen("USERINFO.DAT", "r");
   if(!file) return 0;
   count = fread(data, 1, sizeof(data), file);
   fclose(file);
   return count == sizeof(expected) - 1 && !memcmp(data, expected, count);
}

static int TestGap(void)
{
   const char *lines[31];
   FillGap(lines, sizeof(lines) / sizeof(lines[0]));
   return(WriteLines("door.sys", lines, sizeof(lines) / sizeof(lines[0])) &&
      RunDropFile("door.sys", DOORSYS_GAP, "Fixture Caller", TRUE));
}

static int TestWildcat(void)
{
   const char *lines[57];
   static const char *const suffix[] = {
      "01-02-90","main","gen","Test Sysop","Fixture Alias","23:30","Y","N",
      "Y","14","-4","07/07/90","12:34","11:22","6","3","100","200",
      "Fixture comment","8","9","extra","1000","2000"
   };
   int count = extended ? 55 : 52;
   int i;
   FILE *file;
   char line[256];
   FillGap(lines, 31);
   lines[17] = "3600";
   memcpy(lines + 31, suffix, sizeof(suffix));
   if(extended)
   {
      memmove(lines+25,lines+23,(count-23)*sizeof(*lines));
      lines[23] = "1,3,4";
      lines[24] = "5,6";
      count += 2;
   }
   if(!WriteLines("door.sys", lines, count) ||
      !RunDropFile("door.sys", DOORSYS_WILDCAT, "Fixture Caller", TRUE)) return 0;
   file = fopen("door.sys","r");
   if(!file) return 0;
   for(i = 0; i < count; ++i)
   {
      if(!fgets(line,sizeof(line),file)) break;
      line[strcspn(line,"\r\n")] = 0;
      if(strcmp(line,lines[i]))
      {
         fprintf(stderr,"field %d expected [%s], got [%s]\n",i+1,lines[i],line);
         break;
      }
   }
   i = i == count && fgetc(file) == EOF;
   fclose(file);
   return i;
}

static int TestCallinfo(void)
{
   const char *lines[31];
   size_t index;
   for(index = 0; index < sizeof(lines) / sizeof(lines[0]); ++index)
      lines[index] = "unused";
   lines[0] = "Fixture Caller";
   lines[2] = "Test Lab";
   lines[3] = "42";
   lines[4] = "60";
   lines[5] = "G";
   lines[6] = "secret";
   lines[16] = "555-1212";
   lines[22] = "30";
   lines[28] = "COM0";
   lines[30] = "0";
   return(WriteLines("callinfo.bbs", lines, sizeof(lines) / sizeof(lines[0])) &&
      RunDropFile("callinfo.bbs", CALLINFO, "Fixture Caller", FALSE));
}

static int TestTribbs(void)
{
   static const char *const lines[] = {
      "65536", "Fixture Caller", "secret", "42", "Y", "Y", "60",
      "555-1212", "Test Lab", "01/02/90", "3", "0", "0", "0", "N",
      "Y", "Acceptance BBS", "Test Sysop", "Fixture Alias", "Y"
   };
   return(WriteLines("tribbs.sys", lines, sizeof(lines) / sizeof(lines[0])) &&
      RunDropFile("tribbs.sys", TRIBBSSYS, "Fixture Caller", FALSE));
}

static int TestDoor32(void)
{
   static const char *const lines[] = {
      "0", "0", "0", "Acceptance 1.0", "17", "Fixture Caller",
      "Fixture Alias", "42", "60", "1", "3"
   };
   const tODCaller *record;
   tODDropSource source;
   tODTransport transport;
   static const char *const rates[] = {"0", "4000000", "4000001"};
   const char *copy[11];
   unsigned i;
   memcpy(copy,lines,sizeof(copy));
   for(i = 0; i < 3; ++i)
   {
      copy[2] = rates[i];
      if(!WriteLines("door32.sys",copy,11) ||
         DetectCaller("door32.sys", DOOR32SYS, &record) ||
         remove("door32.sys") || !od_get_dropfile_source(record, &source) ||
         !od_get_dropfile_transport(record, &transport) ||
         transport.method != OD_TRANSPORT_LOCAL || transport.has_handle ||
         !transport.has_baud || transport.baud != strtoul(rates[i],NULL,10) ||
         !source.baud || strcmp(source.baud,rates[i]) ||
         source.local_display != -1 || source.locked_baud) return 0;
      od_free_dropfile(record);
   }
   memcpy(copy,lines,sizeof(copy));
   if(*padded) copy[4] = padded;
   if(!WriteLines("door32.sys", copy, 11)) return 0;
   if(DetectCaller("door32.sys", DOOR32SYS, &record)) return 0;
   if(strcmp(record->number, copy[4]) || strcmp(record->alias, "Fixture Alias"))
      return 0;
   od_free_dropfile(record);
   {
      INT format = DOOR32SYS, category;
      if(!od_inspect_dropfile("door32.sys", OD_DROP_SEARCH, &format, 1,
            &record,&category, NULL, 0, NULL) || category != OD_DROP_IO) return 0;
      if(!od_inspect_dropfile("absent.dir", OD_DROP_SEARCH, &format, 1,
            &record,&category, NULL, 0, NULL) || category != OD_DROP_MISSING) return 0;
   }
#ifdef ODPLAT_NIX
   {
      INT order[] = {BBSDEVDRP, DOOR32SYS}, category;
      FILE *probe;
      int readable;
      const char *issue;
      static const char *const preferred[] = {
         "1.0", "local", "", "Preferred", "fixture-user", "80", "25",
         "Y", "N", "1.332", "", "IBM437", "en-US", "Fixture BBS",
         "Test Board", "Test Sysop", "90", "1", "Y"
      };
      if(!WriteLines("BBSDEV.DRP", preferred, 19) || chmod("BBSDEV.DRP", 0))
         return 0;
      /* Privileged callers may still have read access. */
      probe = fopen("BBSDEV.DRP", "r");
      readable = probe != NULL;
      if(probe) fclose(probe);
      issue = od_inspect_dropfile(".", OD_DROP_SEARCH, order, 2, &record, &category, NULL, 0, NULL);
      if(remove("BBSDEV.DRP")) return 0;
      if(readable ? (issue || record->format != BBSDEVDRP) :
         (!issue || category != OD_DROP_IO)) return 0;
      if(!issue) od_free_dropfile(record);
      if(mkdir("private",0700) || !WriteLines("private/record",preferred,19)
         || symlink("private/record","BBSDEV.DRP") || chmod("private",0))
         return 0;
      probe = fopen("BBSDEV.DRP","r");
      readable = probe != NULL;
      if(probe) fclose(probe);
      issue = od_inspect_dropfile(".", OD_DROP_SEARCH, order, 2, &record, &category, NULL, 0, NULL);
      if(chmod("private",0700) || remove("BBSDEV.DRP") ||
         remove("private/record") || rmdir("private")) return 0;
      if(readable ? (issue || record->format != BBSDEVDRP) :
         (!issue || category != OD_DROP_IO)) return 0;
      if(!issue) od_free_dropfile(record);
   }
#endif
   return RunDropFile("door32.sys", DOOR32SYS, "Fixture Caller", FALSE);
}

static int TestCustom(void)
{
   static const char *const drop[] = { "ignored", "Fixture Caller" };
   static const char *const config[] = {
      "CustomFileName custom.dat", "CustomFileLine Ignore",
      "CustomFileLine UserName"
   };
   memset(&od_control, 0, sizeof(od_control));
   if(!WriteLines("custom.dat", drop, sizeof(drop) / sizeof(drop[0])) ||
      !WriteLines("custom.cfg", config, sizeof(config) / sizeof(config[0])))
      return(0);
   od_control.od_config_file = INCLUDE_CONFIG_FILE;
   od_control.od_config_filename = "custom.cfg";
   od_control.od_disable = DIS_NAME_PROMPT | DIS_CARRIERDETECT |
      DIS_TIMEOUT | DIS_BPS_SETTING | DIS_LOCAL_INPUT;
   od_control.od_silent_mode = TRUE;
   od_control.od_noexit = TRUE;
   fprintf(stderr, "custom.dat: initializing\n");
   od_init();
   fprintf(stderr, "custom.dat: initialized\n");
   if(od_control.od_info_type != CUSTOM ||
      strcmp(od_control.user_name, "Fixture Caller") != 0)
   {
      od_exit(0, FALSE);
      return(0);
   }
   fprintf(stderr, "custom.dat: shutting down\n");
   od_exit(0, FALSE);
   fprintf(stderr, "custom.dat: shut down\n");
   return(1);
}

static int WriteCanonicalExitInfo(size_t size)
{
   unsigned char *bytes;
   FILE *file;
   int result = 0;
   bytes = (unsigned char *)calloc(size, 1);
   if(bytes == NULL)
      return(0);
   /* The historical records are little-endian and byte packed.  num_calls
    * begins at byte two in every EXITINFO variant. */
   if(size >= 452)
   {
      bytes[241] = 14;
      memcpy(bytes + 242, "Fixture Caller", 14);
      bytes[size >= 2363 ? 691 : 373] = 42;
      bytes[2] = 0x78;
      bytes[3] = 0x56;
      bytes[4] = 0x34;
      bytes[5] = 0x12;
   }
   file = fopen("exitinfo.bbs", "wb");
   if(file != NULL)
   {
      if(fwrite(bytes, 1, size, file) == size)
         result = fclose(file) == 0;
      else
         fclose(file);
   }
   free(bytes);
   return(result);
}

static int TestExitInfoSize(size_t size, BYTE expected_type)
{
   static const char *const dorinfo[] = {
      "Acceptance BBS", "Test", "Sysop", "COM0", "0", "0",
      "Fixture", "Caller", "Test Lab", "1", "42", "60"
   };
   int result;
   FILE *file;
   unsigned char calls[4];
   if(!WriteCanonicalExitInfo(size) ||
      !WriteLines(expected_type == EXITINFO ? "DorInfo1.DeF" : "dorinfo1.def", dorinfo,
         sizeof(dorinfo) / sizeof(dorinfo[0])))
      return(0);
   result = RunDropFile("exitinfo.bbs", expected_type, "Fixture Caller",
      FALSE);
   if(!result || od_control.system_calls != 0x12345679UL)
      return(0);
   file = fopen("exitinfo.bbs", "rb");
   if(file == NULL || fseek(file, 2, SEEK_SET) != 0 ||
      fread(calls, 1, sizeof(calls), file) != sizeof(calls))
   {
      if(file != NULL) fclose(file);
      return(0);
   }
   result = fclose(file) == 0 && calls[0] == 0x79 && calls[1] == 0x56 &&
      calls[2] == 0x34 && calls[3] == 0x12;
   return(result);
}

static int TestExitInfo(void)
{
   return(TestExitInfoSize(452, EXITINFO));
}

static int TestQbbs(void)
{
   return(TestExitInfoSize(902, QBBS275EXITINFO));
}

static int TestRa1(void)
{
   return(TestExitInfoSize(1493, RA1EXITINFO));
}

static int TestRa2(void)
{
   return(TestExitInfoSize(2363, RA2EXITINFO));
}

typedef int (*tDropFileTest)(void);

typedef struct
{
   const char *name;
   tDropFileTest function;
} tDropFileCase;

static void Cleanup(void)
{
   remove("door.sys.od-new");
   remove("SYSINFO.DAT");
   remove("USERINFO.DAT");
   remove("dorinfo1.def");
   remove("DorInfo1.DeF");
   remove("chain.txt");
   remove("sfdoors.dat");
   remove("door.sys");
   remove("callinfo.bbs");
   remove("tribbs.sys");
   remove("door32.sys");
   remove("custom.dat");
   remove("custom.cfg");
   remove("exitinfo.bbs");
}

static int TestWidths(char **argv)
{
   const char *tri[] = {"17", "", "", "42", "Y", "Y", "60", "555", "City",
      "01/02/90", "3", "0", "0", "0", "N", "Y", "Test BBS", "Sysop", "", "Y"};
   const char *door[] = {"0", "0", "0", "Test BBS", "17", "", "", "42", "60", "1", "3"};
   int tribbs = !strcmp(argv[1], "tribbs");
   int width = atoi(argv[3]), i;
   const char *path = tribbs ? "tribbs.sys" : "door32.sys";
   const char **fields = tribbs ? tri : door;
   const tODCaller *record;
   char name[64], alias[64], line[128];
   FILE *f = fopen(path, "wb");
   if(!f || width < 1 || width >= (int)sizeof(name)) return 0;
   memset(name, '1', width);
   memset(alias, '2', width);
   alias[width] = name[width] = 0;
   fields[tribbs ? 1 : 5] = name;
   fields[tribbs ? 18 : 6] = alias;
   for(i = 0; i < (tribbs ? 20 : 11); ++i)
      fprintf(f, "%s%s", fields[i], !strcmp(argv[4], "lf") ? "\n" : "\r\n");
   fclose(f);
   ODTestConfigureLocal();
   od_control.od_disable &= ~DIS_INFOFILE;
   od_control.od_force_local = FALSE;
   strcpy(od_control.info_path, path);
   if(!strcmp(argv[2], "saved"))
   {
      if(DetectCaller(path, NO_DOOR_FILE, &record)) return 0;
      if(strcmp(name, record->name) || strcmp(alias, record->alias)) return 0;
      od_init_from(record);
      od_free_dropfile(record);
   }
   else od_init();
   name[35] = alias[35] = 0;
   i = !strcmp(name, od_control.user_name) && !strcmp(alias, od_control.user_handle)
      && od_control.user_security == 42 && od_control.od_node == 3
      && od_control.user_timelimit == 60;
   od_exit(0, FALSE);
   if(!i || !tribbs) return i;
   memset(name, '1', width);
   memset(alias, '2', width);
   f = fopen(path, "r");
   if(!f) return 0;
   for(i = 0; i < 20; ++i)
   {
      if(!fgets(line,sizeof(line),f)) break;
      line[strcspn(line,"\r\n")] = 0;
      if((i == 1 || i == 6 || i == 10 || i == 18) && strcmp(line, fields[i])) break;
   }
   fclose(f);
   return i == 20;
}

int main(int argc, char **argv)
{
   static const tDropFileCase cases[] = {
#ifdef ODPLAT_NIX
      { "bbsdev", TestLocalBBSDev },
#endif
      { "dorinfo", TestDorinfo },
      { "sysinfo", TestSysInfo },
      { "occupied", TestOccupiedStage },
      { "userinfo", TestUserInfo },
      { "chain", TestChain },
      { "chain-negative", TestChain },
      { "wildcat-extra", TestWildcat },
      { "sfdoors", TestSfdoors },
      { "doorway", TestDoorway },
      { "doorway-local", TestDoorwayLocal },
      { "gap", TestGap },
      { "wildcat", TestWildcat },
      { "callinfo", TestCallinfo },
      { "tribbs", TestTribbs },
      { "door32", TestDoor32 },
      { "custom", TestCustom },
      { "exitinfo", TestExitInfo },
      { "qbbs275", TestQbbs },
      { "ra1", TestRa1 },
      { "ra2", TestRa2 }
   };
   size_t index;
   int result;

   if(argc == 5)
   {
      Cleanup();
      result = TestWidths(argv);
      Cleanup();
      return !result;
   }
   extended = argc > 1 && !strcmp(argv[1],"wildcat-extra");
   negative = argc > 1 && !strcmp(argv[1],"chain-negative");
   doorway_marker = argc > 1 && !strcmp(argv[1], "doorway-local");
   inspect = argc == 3 && !strcmp(argv[2], "inspect");
   if(argc == 4 && !strcmp(argv[3],"boundary"))
   {
      memset(padded,'0',252);
      strcpy(padded+252,"17");
      inspect = !strcmp(argv[2],"inspect");
   }
   else if(argc != 2 && !inspect)
      return(2);
   Cleanup();
   for(index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index)
   {
      if(strcmp(argv[1], cases[index].name) == 0)
      {
         result = cases[index].function() ? 0 : 1;
         Cleanup();
         return(result);
      }
   }
   Cleanup();
   return(3);
}
