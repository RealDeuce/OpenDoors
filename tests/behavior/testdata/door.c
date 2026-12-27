/* Standalone C consumer. Use the explicit override API, not the legacy parser. */
#include <OpenDoor.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define LOCK_PATH(name) L##name
#else
#define LOCK_PATH(name) name
#endif

/* The holder and contenders use different participant slots and processes. */
static const char *DetectCaller(const char *path, INT format, const tODCaller **record)
{
   return od_inspect_dropfile(path, OD_DROP_DETECT, &format, 1, record,
      NULL, NULL, 0, NULL);
}

static int hold_ticket(void)
{
   od_control.od_force_local = TRUE;
   od_control.od_silent_mode = TRUE;
   od_control.od_noexit = TRUE;
   od_control.od_disable = DIS_INFOFILE | DIS_NAME_PROMPT | DIS_LOCAL_INPUT;
   assert(od_reserve_configure("nodes.syn"));
   od_init();
   assert(od_reserve_request("Players"));
   assert(od_reserve_wait(0) == OD_RESERVE_ACQUIRED);
   fputs("ready\n", stderr);
   assert(getchar() == 'x');
   /* Teardown must release an outstanding ticket. */
   od_exit(0, FALSE);
   return 0;
}

static int chat_steps;

static void ODCALLBACK decline_chat(void)
{
   assert(chat_steps == 0);
   ++chat_steps;
   od_control.od_chat_active = FALSE;
}

static void ODCALLBACK after_chat(void)
{
   assert(chat_steps == 1);
   ++chat_steps;
}

int main(int argc, char **argv)
{
   const char *scenario = getenv("CASE");
   const tODExitInfo *info;
   WORD fields = OD_OVERRIDE_DROP | OD_OVERRIDE_SILENT | OD_OVERRIDE_TIMELEFT
      | OD_OVERRIDE_SECURITY | OD_OVERRIDE_NODE | OD_OVERRIDE_GRAPHICS
      | OD_OVERRIDE_COLUMNS | OD_OVERRIDE_ROWS | OD_OVERRIDE_BBSNAME
      | OD_OVERRIDE_LOCATION;
   const char *policy = getenv("OD_TEST_POLICY");
   int lost = !strcmp(scenario, "lost");
   int notify = !strcmp(scenario, "notify");
   int stream = !strcmp(scenario, "stdio") || notify;
   char first[4], second[4], number[4];
   char answer;
   int registry = !strcmp(scenario, "registry");
   tODFileLock *held = NULL, *other = NULL, *temp = NULL;
   if(!strcmp(scenario, "editor"))
   {
      tODTerminal *t = od_terminal_open();
      WORD w,h;
      BOOL ex;
      DWORD key;
      int i,rc;
      tODCanvas *frame = od_canvas_create(1,1);
      tODGlyph star = {0x2654,1,14,213,4};
      assert(od_canvas_put(frame,0,0,&star));
      assert(od_canvas_capabilities(frame,t,OD_CANVAS_UTF8)==(OD_CANVAS_AVAILABLE|OD_CANVAS_UTF8));
      assert(od_canvas_present(frame,t,OD_CANVAS_UTF8|OD_CANVAS_INDEXED,4,2));
      od_canvas_free(frame);
      assert(t && od_terminal_size(t,&w,&h) && w==80 && h==24);
      for(i=0;i<2;++i)
      {
         do { rc=od_terminal_poll(t,&key,&ex); } while(!rc);
         assert(rc==1 && (i ? !ex && key==233 : ex && key==OD_KEY_UP));
      }
      assert(od_terminal_close(t));
      assert(od_terminal_close(od_terminal_open()));
      assert(getchar()=='X');
      od_control.od_force_local = od_control.od_silent_mode = od_control.od_noexit = TRUE;
      od_control.od_disable = DIS_INFOFILE | DIS_NAME_PROMPT | DIS_LOCAL_INPUT;
      od_init();
      od_exit(0,FALSE);
      return 0;
   }
   if(!strcmp(scenario, "lockholder"))
   {
#ifdef _WIN32
      const tODPathChar *file = L"\x03a9.lck";
#else
      const tODPathChar *file = "\xce\xa9.lck";
#endif
      assert(od_lock_file(file, TRUE, 0, OD_LOCK_NATIVE, &temp, NULL) == OD_RESERVE_ACQUIRED);
      assert(od_unlock_file(temp));
      assert(od_lock_file(LOCK_PATH("game.lck"), TRUE, 0, OD_LOCK_PORTABLE, &held, NULL) == OD_RESERVE_ACQUIRED);
      fputs("ready\n", stderr);
      getchar();
      return 1;
   }
   if(lost)
   {
      assert(od_lock_file(LOCK_PATH("game.lck"), TRUE, 0, OD_LOCK_PORTABLE, &held, NULL) == OD_RESERVE_ACQUIRED);
      assert(od_unlock_file(held));
      assert(od_lock_file(LOCK_PATH("game.lck"), FALSE, 0, OD_LOCK_PORTABLE, &temp, NULL) == OD_RESERVE_PENDING && !temp);
      assert(od_lock_file(LOCK_PATH("game.lck"), FALSE, 25, OD_LOCK_PORTABLE, &temp, NULL) == OD_RESERVE_PENDING && !temp);
      assert(od_lock_file(LOCK_PATH("player.lck"), FALSE, 0, OD_LOCK_PORTABLE, &held, NULL) == OD_RESERVE_ACQUIRED);
      assert(od_lock_file(LOCK_PATH("scores.lck"), FALSE, 0, OD_LOCK_PORTABLE, &other, NULL) == OD_RESERVE_ACQUIRED);
   }
   if(!strcmp(scenario, "holder")) return hold_ticket();
   if(!strcmp(scenario, "services"))
   {
      od_control.od_logfile = INCLUDE_LOGFILE;
      strcpy(od_control.od_logfile_name, "session.log");
   }
   if(!strcmp(scenario, "chat"))
   {
      od_control.od_cbefore_chat = decline_chat;
      od_control.od_cafter_chat = after_chat;
   }
   if(registry) assert(od_reserve_configure("nodes.syn"));
   assert(argc == 5 && !od_get_exit_info());
   if(!strcmp(scenario, "handle"))
   {
      assert(od_is_stream_socket(strtoul(argv[2], NULL, 10)));
      assert(!od_is_stream_socket(2));
   }
   if(!strcmp(scenario, "native"))
   {
      INT count;
      char **args = od_split_cmd_line("-MAXTIME \"two words\"", &count);
      assert(args && count == 4 && !strcmp(args[0], "") && !strcmp(args[1], "-MAXTIME"));
      assert(!strcmp(args[2], "\"two") && !strcmp(args[3], "words\""));
      od_free_split_cmd_line(args);
      args = od_split_cmd_line("-MAXTIME 6", &count);
      assert(args && count == 3);
      od_parse_cmd_line(count, args);
      od_free_split_cmd_line(args);
   }
   if(!strcmp(scenario, "config"))
   {
      od_control.od_config_file = INCLUDE_CONFIG_FILE;
      od_control.od_config_filename = "door.cfg";
   }
   od_control.od_noexit = TRUE;
   od_control.od_silent_mode = TRUE;
   assert(od_set_dropfile_path(argv[1]));
   if(!strcmp(policy, "primary")) od_control.od_disable |= DIS_WILDCAT;
   if(!strncmp(policy, "readonly", 8)) od_control.od_disable |= DIS_WRITEBACK | DIS_RIP_CLEAR;
   if(!strcmp(policy, "local-eof"))
      od_control.od_disable |= DIS_REMOTE_STDIO | DIS_WRITEBACK | OD_EOF_DISCONNECT;
   else if(!strcmp(policy, "local-stream")) od_control.od_disable |= DIS_REMOTE_STDIO | DIS_WRITEBACK;
   else if(!strcmp(scenario, "stdio")) assert(od_set_port(0));
   if(!strcmp(scenario, "telnet") || !strcmp(scenario,"page-binary"))
      assert(od_set_telnet_binary_fallback(TRUE, TRUE));
   else if(!strcmp(scenario,"page-nvt") || !strcmp(scenario,"canvas"))
      assert(od_set_telnet_binary_fallback(FALSE, FALSE));
   else if(!stream)
   {
      fields |= OD_OVERRIDE_CONNECTION;
      od_control.od_open_handle = strtoul(argv[2], NULL, 10);
      od_control.od_use_socket = strcmp(scenario, "handle") != 0;
   }
   if(atoi(argv[4]))
   {
      fields |= OD_OVERRIDE_USERNAME | OD_OVERRIDE_ENCODING;
      strcpy(od_control.user_name, "Guest");
      od_control.od_cp437_to_utf8_out = TRUE;
   }
   strcpy(od_control.system_name, "Test BBS");
   strcpy(od_control.user_location, "Portland");
   od_control.user_timelimit = 20;
   od_control.od_node = notify || !strncmp(policy, "local-", 6) ? 7 : 0;
   od_control.user_security = 0;
   if(!strcmp(scenario, "identity"))
   {
      fields &= ~(OD_OVERRIDE_COLUMNS | OD_OVERRIDE_ROWS);
      fields |= OD_OVERRIDE_TIME;
      od_control.od_maxtime = 7;
   }
   else
   {
      od_control.user_screenwidth = 100;
      od_control.user_screen_length = !strcmp(scenario, "geometry") ? 23 : 40;
   }
   od_control.user_ansi = strcmp(argv[3], "off") != 0;
   od_control.user_avatar = !strcmp(argv[3], "avatar");
   od_control.user_rip = !strcmp(argv[3], "rip");
   assert(od_set_overrides(fields));
   if(lost)
   {
      od_control.user_security = 18;
      assert(od_set_overrides(OD_OVERRIDE_SECURITY));
   }
   if(!strcmp(scenario, "dorinfo") || !strcmp(scenario, "gap"))
   {
      const tODCaller *r = NULL;
      int dor = !strcmp(scenario, "dorinfo");
      assert(!DetectCaller(argv[1], dor ? DORINFO1 : DOORSYS_GAP, &r));
      assert(od_check_wildcat(r, NULL, TRUE, NULL, 0, NULL) == OD_DROP_OK);
      assert(!strcmp(r->node, dor ? "10" : "7"));
      assert(!strcmp(r->name, dor ? "CaLLeR" : "Caller"));
      if(dor) assert(!remove(argv[1]));
      od_init_from(r);
      od_free_dropfile(r);
   }
   else if(!strcmp(scenario, "identity") || !strcmp(scenario, "bbsdev") || !strcmp(scenario, "doordrop"))
   {
      const tODCaller *caller = NULL;
      tODDropSource source;
      tODTransport transport;
      assert(od_local_stdio_compatible(argv[1], TRUE) == (strcmp(scenario, "identity") != 0));
      assert(DetectCaller(argv[1], DORINFO1, &caller) && !caller);
      if(!strcmp(scenario, "identity"))
      {
         INT category;
         INT order[] = {DORINFO1, DOOR32SYS, BBSDEVDRP};
         const char *why = DetectCaller(".", NO_DOOR_FILE, &caller);
         assert(why && strstr(why, "ambiguous") && !caller);
         assert(od_inspect_dropfile("blank.dat", OD_DROP_READ, order + 1, 1, &caller, &category, NULL, 0, NULL));
         assert(category == OD_DROP_INVALID);
         assert(!od_inspect_dropfile("blank.dat", OD_DROP_READ | OD_DROP_ALLOW_BLANK_ACCOUNT,
            order + 1, 1, &caller, &category, NULL, 0, NULL));
         assert(!*caller->id && !*caller->number);
         od_free_dropfile(caller);
         assert(od_inspect_dropfile(".", OD_DROP_SEARCH, order, 1, &caller, &category, NULL, 0, NULL));
         assert(category == OD_DROP_MISSING);
         order[0] = BBSDEVDRP;
         assert(od_inspect_dropfile(".", OD_DROP_SEARCH, order, 2, &caller, &category, NULL, 0, NULL));
         assert(category == OD_DROP_INVALID);
         order[0] = DORINFO1;
         assert(!od_inspect_dropfile(".", OD_DROP_SEARCH, order, 3, &caller, &category, NULL, 0, NULL));
         assert(category == OD_DROP_OK);
         assert(strstr(caller->path, "door32.sys"));
      }
      else
      {
         INT format = !strcmp(scenario, "bbsdev") ? BBSDEVDRP : DOORDROPINI;
         assert(!od_inspect_dropfile("caller.data", OD_DROP_READ, &format, 1, &caller, NULL, NULL, 0, NULL));
         assert(!remove("caller.data"));
      }
      assert(!strcmp(caller->node, "7"));
      if(!strcmp(scenario, "identity"))
      {
         assert(caller->format == DOOR32SYS && !caller->utf8);
         assert(!strcmp(caller->name, "RealDeuce") && !strcmp(caller->alias, "MixedCASE"));
         assert(!strcmp(caller->number, "65553") && !strcmp(caller->connection, "telnet"));
      }
      else if(!strcmp(scenario, "bbsdev"))
      {
         assert(caller->format == BBSDEVDRP && caller->utf8);
         assert(!strcmp(caller->name, "Caller with original UTF-8 spelling beyond 36 bytes 🔑"));
         assert(!strcmp(caller->id, "🔑:7"));
      }
      else assert(caller->format == DOORDROPINI && !strcmp(caller->id, "ID-7"));
      assert(!remove(argv[1]));
      assert(od_get_dropfile_source(caller, &source));
      assert(od_get_dropfile_transport(caller, &transport));
      if(caller->format == DOOR32SYS)
         assert(transport.method == OD_TRANSPORT_TELNET && transport.has_handle &&
            !transport.handle && transport.has_baud && transport.baud == 38400);
      assert(!strcmp(source.security, "42") && source.ansi);
      if(caller->format == DOOR32SYS)
         assert(!strcmp(source.baud, "38400") && source.local_display == -1);
      else if(caller->format == BBSDEVDRP)
         assert(!source.baud && source.local_display == 0 && !strcmp(source.rows, "25"));
      else assert(!strcmp(source.seconds,"115") && !source.rows);
      od_init_from(caller);
      od_free_dropfile(caller);
   }
   else od_init();
   assert(!od_get_exit_info() && od_control.od_silent_mode);
   assert(!!od_control.od_use_socket == (!stream && strcmp(scenario, "handle") != 0));
   assert(od_set_silent(FALSE) && !od_control.od_silent_mode);
   assert(od_set_silent(TRUE) && od_control.od_silent_mode);
   fprintf(stderr, "@open %s|%s|%s|%u|%u|%u|%u|%d%d%d|%d\n",
      od_control.user_name, od_control.user_location, od_control.system_name,
      (unsigned)od_control.user_security, (unsigned)od_control.od_node,
      (unsigned)od_control.user_screenwidth, (unsigned)od_control.user_screen_length,
      !!od_control.user_ansi, !!od_control.user_avatar,
      !!od_control.user_rip, od_control.user_timelimit);
   if(!strcmp(scenario, "legacy"))
   {
      char path[4096];
      assert(od_control_get() == &od_control);
      assert(od_get_dropfile_path(path, sizeof(path)) == strlen(argv[1]) + 1);
      assert(!strcmp(path, getenv("EXPECT_PATH")));
      assert(od_carrier());
      od_notify_hangup();
      assert(od_carrier());
      assert(od_enable_unsolicited_output(FALSE));
      assert(!od_enable_unsolicited_output(FALSE));
      assert(od_reset_inactivity());
      od_sleep(1);
   }
   if(registry)
   {
      assert(od_reserve_request("Players"));
      assert(od_reserve_wait_until(0, 0) == OD_RESERVE_PENDING);
      assert(od_reserve_wait(0) == OD_RESERVE_PENDING);
      assert(od_reserve_end());
   }
   if(!strcmp(scenario, "lines"))
   {
      DWORD seconds;
      WORD ms;
      tODInputEvent event;
      od_get_time(&seconds, &ms);
      assert(!od_get_input_until(&event, seconds, ms, GETIN_NORMAL));
   }
   if(!strcmp(scenario, "identity"))
   {
      BOOL local, keyed;
      const char *id, *number;
      assert(od_get_launch_info(&local, &id, &number, NULL) == DOOR32SYS);
      assert(od_get_launch_info(NULL, NULL, NULL, &keyed) == DOOR32SYS && !keyed);
      assert(!local && !strcmp(id,"65553") && !strcmp(number,id));
      char utf[]="Rene\314\201e\346\235\216";
      assert(od_fit_utf8(utf,sizeof(utf)-1,6,'?')==6);
      assert(!memcmp(utf,"Ren\202e?",6));
      char fitted[] = " \033R\0en\202e\177! ";
      assert(od_fit_text(fitted, sizeof(fitted) - 1, 5) == 5);
      assert(!memcmp(fitted, "Ren\202e", 5));
      assert(!strcmp(od_display_name(), "Mixedcase"));
      assert(od_terminal_fits(80, 23) && !od_terminal_fits(80, 24));
      fprintf(stderr, "@identity %s|%s|%s\n", od_get_user_id(),
         od_control.user_name, od_control.user_handle);
      od_control.key_moretime = od_control.key_lesstime = 0;
      assert(!od_control.key_moretime && !od_control.key_lesstime);
   }
   if(!strcmp(scenario, "bbsdev"))
   {
      WORD w,h;
      DWORD local=od_screen_generation(FALSE), remote=od_screen_generation(TRUE);
      assert(!od_physical_size(&w,&h));
      od_kernel();
      assert(od_screen_generation(FALSE)==local && od_screen_generation(TRUE)==remote);
      INT sent;
      fprintf(stderr, "@key %s\n", od_get_user_id());
      assert(od_send("\xe9\x9b\xaa", 3, &sent, 1000) == OD_SEND_OK && sent == 3);
      assert(od_screen_generation(FALSE)==local && od_screen_generation(TRUE)!=remote);
   }
   if(!strcmp(scenario, "plain") || !strcmp(scenario, "gap"))
   {
      od_control.od_error = ERR_NONE;
      od_set_color(L_YELLOW, D_BLACK);
      assert(od_control.od_error == (!strcmp(scenario, "plain") ? ERR_NOGRAPHICS : ERR_NONE));
      od_control.od_error = ERR_NONE;
   }
   if(!strcmp(scenario, "stdio"))
   {
      assert(!od_local_display_is_tty());
      od_autodetect(0);
      assert(!od_control.user_ansi);
   }
   if(!strcmp(scenario, "telnet"))
   {
      INT sent;
      BOOL rx, tx, reported;
      assert(od_get_telnet_binary(&rx, &tx, &reported) && rx && tx && !reported);
      assert(od_send("\r\xff", 2, &sent, 1000) == OD_SEND_OK && sent == 2);
   }
   if(!strcmp(scenario, "events"))
   {
      od_control.od_error = ERR_NONE;
      od_set_dtr(TRUE);
      assert(od_control.od_error == ERR_GENERALFAILURE);
      od_control.od_error = ERR_NONE;
      assert(od_set_user_8bit(FALSE) && !od_get_user_8bit());
      assert(od_set_user_8bit(TRUE) && od_get_user_8bit());
      od_set_input_utf8(TRUE);
      od_clear_keybuffer();
      assert(!od_key_pending());
   }
   if(!strcmp(scenario, "services"))
   {
      const char *args[] = {"sh", "-c", "exit $RESULT", NULL};
      const char *env[] = {"RESULT=7", NULL};
      assert(od_log_open() && od_log_write("Vote recorded 100%"));
      assert(od_spawn("printf audit > child.txt; exit 3"));
      assert(od_spawnvpe(P_WAIT, "/bin/sh", args, env) == 7);
   }
   if(!strcmp(scenario, "menu"))
   {
      assert(od_send_file("banner"));
      assert(od_send_file_section("parts.asc", "TWO"));
      assert(od_list_files("FILES.BBS"));
   }
   if(!strcmp(scenario, "operator"))
   {
      tODBitmapMode mode = {32, 24, 0, 0, OD_BITMAP_INDEX8, 2};
      tODBitmap *bitmap;
      assert(od_local_bitmap_open(&mode, &bitmap) == OD_BITMAP_UNAVAILABLE && !bitmap);
      assert(!od_set_personality("STANDARD") && od_control.od_error == ERR_UNSUPPORTED);
      od_control.od_error = ERR_NONE;
      od_set_statusline(STATUS_NORMAL);
      assert(od_control.od_error == ERR_UNSUPPORTED);
      od_control.od_error = ERR_NONE;
   }
   if(!strcmp(scenario, "bitmap"))
   {
      assert(od_set_silent(FALSE));
   }
   if(!strcmp(scenario, "geometry") || !strcmp(scenario, "identity"))
   {
      tODGeometry g;
      int supplied = !strcmp(scenario, "geometry");
      assert(od_get_geometry(&g));
      assert(g.columns == (supplied ? 100 : 80) && g.rows == (supplied ? 23 : 25));
      assert(g.page_length == 23 && g.row_source == (supplied ? OD_SIZE_SUPPLIED : OD_SIZE_DEFAULT));
      assert(g.column_source == g.row_source && g.page_source == g.row_source);
   }
   od_disp_str("Ren\202e `%> ");
   if(!strncmp(scenario,"page-",5))
   {
      const char text[] = "A\r\nB\nC\r\nD\rE\n\fF\r";
      int i, n = sizeof(text)-1;
      for(i=0;i<=n;++i)
      {
         tODPager p = {0};
         assert(od_page_chunk(&p,text,i)==i);
         assert(od_page_chunk(&p,NULL,0)==0);
         assert(od_page_chunk(&p,text+i,n-i)==n-i);
         assert(od_finish_page(&p) && od_finish_page(&p));
      }
   }
   if(!strcmp(scenario, "pager"))
   {
      tODPager page = {2,1,0};
      tODReadOptions o = {0};
      DWORD k;
      char text[32];
      FILE *fp = fopen("ref.txt","rb");
      int n, at = 0, length;
      assert(fp);
      length = (int)fread(text,1,sizeof(text),fp);
      fclose(fp);
      assert(od_page_chunk(&page,"A\r",2)==2);
      while(at < length) {
         n = od_page_chunk(&page,text+at,length-at);
         assert(n>=0);
         if(!n) {
            assert(od_pause(&k,"More?",FALSE,&o)==OD_READ_OK);
            if(k=='q') break;
            if(k=='=') page.rows=0;
            page.lines=0;
         }
         at+=n;
      }
      assert(at==length && !page.rows);
      page.rows=1; page.lines=0;
      assert(od_page_chunk(&page,"E\nskip",6)==2);
      assert(od_pause(&k,"End?",FALSE,&o)==OD_READ_OK && k=='q');
   }
   if(!strcmp(scenario,"on-demand"))
   {
      tODChoicePage p={65536,65539,2,4,2,"< ","> ","Q"};
      tODReadOptions o={0};
      const char *first[]={"A","B"}, *last[]={"C"};
      DWORD index=0;
      int rc;
      od_set_attrib(7);
      do {
         rc=od_select_page(&index,p.first==65536?first:last,p.first==65536?2:1,&p,&o);
         p.first=index;
      } while(rc==OD_READ_PAGE);
      assert(rc==OD_READ_OK && index==65538);
      assert(od_select_page(&index,last,1,&p,&o)==OD_READ_CANCELLED);
   }
   if(!strcmp(scenario, "choices"))
   {
      tODReadOptions o = {0};
      const char *items[] = {"One","Two","Three"};
      WORD i;
      DWORD key;
      assert(od_pause(&key, "Any?", FALSE, &o)==OD_READ_OK && key==0);
      assert(od_pause(&key, "Enter?", TRUE, &o)==OD_READ_OK && key==13);
      assert(od_select(&i, items, 3, 2, &o)==OD_READ_OK && i==2);
      assert(od_select(&i, items, 1, 1, &o)==OD_READ_CANCELLED);
   }
   if(!strcmp(scenario, "frame"))
   {
      tODInputEvent event;
      DWORD s, now;
      WORD ms, tick;
      while(!od_key_pending()) od_sleep(1);
      assert(!od_poll_input(&event, GETIN_UNICODE, &s, &ms));
      od_disp("!", 1, TRUE);
      for(now = 0; now < 10; ++now) { od_sleep(10); od_kernel(); }
      assert(od_poll_input(&event, GETIN_UNICODE, &s, &ms));
      assert(event.EventType == EVENT_EXTENDED_KEY && event.chKeyPress == OD_KEY_UP);
      od_get_time(&now, &tick);
      assert(now * 1000 + tick >= s * 1000 + ms + 30);
      assert(od_poll_input(&event, GETIN_UNICODE, &s, &ms));
      assert(event.dwCodePoint == 0x1f511);
      for(now = 0; now < 30; ++now) { od_sleep(10); od_kernel(); }
      od_disp("?", 1, TRUE);
      for(now = 0; now < 10; ++now) { od_sleep(10); od_kernel(); }
      for(now = 0; now < 3; ++now)
      {
         assert(od_poll_input(&event, GETIN_UNICODE, &s, &ms));
         assert(event.EventType == EVENT_CHARACTER && event.chKeyPress == "\033[A"[now]);
      }
      assert(od_poll_input(&event, GETIN_UNICODE, &s, &ms));
      assert(event.btFlags == OD_INPUT_MALFORMED);
      assert(od_poll_input(&event, GETIN_UNICODE, &s, &ms));
      assert(event.chKeyPress == 'X' && s * 1000 + ms >= 250);
      od_get_input_time(&now, &tick);
      assert(s == now && ms == tick);
   }
   if(!strcmp(scenario,"canvas"))
   {
      tODCanvas *c=od_canvas_create(3,1);
      tODGlyph g={233,1,14,213,4};
      WORD style=OD_CANVAS_REMOTE|OD_CANVAS_UTF8|OD_CANVAS_INDEXED|OD_CANVAS_WIDE;
      assert(od_canvas_capabilities(c,NULL,style)==(OD_CANVAS_AVAILABLE|(style & ~OD_CANVAS_REMOTE)));
      assert(!od_canvas_capabilities(c,NULL,0));
      assert(c && od_canvas_put(c,0,0,&g));
      g.scalar=0x4e01;g.width=2;
      assert(od_canvas_put(c,1,0,&g));
      assert(od_canvas_present(c,NULL,style, 0, 0));
      assert(od_canvas_present(c,NULL,style, 0, 0));
      assert(od_canvas_present(c,NULL,style,40,12));
      assert(od_canvas_present(c,NULL,style,40,12));
      assert(od_canvas_present(c,NULL,style,98,39));
      assert(od_canvas_present(c,NULL,style,65535,65535));
      assert(od_canvas_present(c,NULL,style, 0, 0));
      g.scalar='X';g.width=1;
      assert(od_canvas_put(c,1,0,&g));
      assert(od_canvas_present(c,NULL,style, 0, 0));
      g.scalar=160;
      assert(od_canvas_put(c,0,0,&g));
      assert(od_canvas_present(c,NULL,OD_CANVAS_REMOTE, 0, 0));
      od_canvas_invalidate(c,FALSE);
      assert(od_canvas_present(c,NULL,OD_CANVAS_REMOTE, 0, 0));
      od_canvas_invalidate(c,TRUE);
      assert(od_canvas_present(c,NULL,OD_CANVAS_REMOTE, 0, 0));
      od_disp("!",1,TRUE);
      assert(od_canvas_present(c,NULL,OD_CANVAS_REMOTE, 0, 0));
      od_canvas_free(c);
   }
   if(!strcmp(scenario,"batch") || !strcmp(scenario,"batch-plain"))
   {
      static tODLiteralRun runs[]={{"A",1,4},{"%",1,4},{"B",1,2}};
      int i;
      if(od_supports_color()) od_set_attrib(7);
      od_disp("|",1,TRUE);
      for(i=0;i<3;++i) od_write_literal(runs[i].data,1,runs[i].attribute);
      od_disp("!|",2,TRUE);
      assert(od_print_batch(runs,3));
      od_disp("!",1,TRUE);
   }
   if(!strcmp(scenario, "literal") || !strcmp(scenario, "fallback"))
   {
      BOOL graphics = !strcmp(scenario, "literal");
      assert(!!od_supports_color() == graphics && !!od_supports_cursor() == graphics);
      if(graphics) od_set_attrib(14);
      od_write_literal("\140red\140%\202", 7, 4);
      {
         tODReadOptions o={0};
         DWORD k;
         o.flags=OD_PAUSE_INLINE|OD_PAUSE_ATTRIBUTE;
         o.mask=4;
         assert(od_pause(&k,"Go?",FALSE,&o)==OD_READ_OK && k=='x');
      }
      od_disp("!", 1, TRUE);
   }
   if(!strcmp(scenario, "integer"))
   {
      tODReadOptions o = {0};
      INT32 value;
      assert(od_read_integer(&value, 5, 20, "!", &o, 14) == OD_READ_OK && value == 18);
      o.default_value = 11;
      o.flags = OD_READ_DEFAULT;
      assert(od_read_integer(&value, 5, 20, NULL, &o, -1) == OD_READ_OK && value == 11);
      o.flags = 0;
      assert(od_read_integer(&value, -2147483647L-1, 0, NULL, &o, -1) == OD_READ_OK && value == -2147483647L-1);
   }
   if(strstr(scenario, "-warning"))
   {
      tODReadOptions o = {0};
      char line[5];
      DWORD before = od_screen_generation(TRUE);
      assert(od_set_door_messages("[warn]",NULL));
      assert(od_set_door_time_limit(10,9));
      o.flags = OD_READ_DISCARD;
      if(strcmp(scenario, "silent-warning")) o.flags |= OD_READ_ECHO;
      if(!strcmp(scenario,"mask-warning")) o.mask = '*';
      assert(od_read_prompt(line,3,NULL,&o)==OD_READ_OK && !strcmp(line,"aX"));
      assert(before != od_screen_generation(TRUE));
      o.flags = OD_READ_CONTROLS;
      assert(od_read_prompt(line,5,"",&o)==OD_READ_OK && *line==8);
      assert(od_read_prompt(line,5,"",&o)==OD_READ_OK && *line==5);
   }
   if(!strcmp(scenario, "prompt"))
   {
      tODReadOptions o = {0};
      char line[16];
      o.flags = OD_READ_DEADLINE;
      assert(od_read_prompt(line, sizeof(line), NULL, &o) == OD_READ_TIMEOUT);
      o.flags = 0;
      assert(od_read_prompt(line, sizeof(line), NULL, &o) == OD_READ_OK && !strcmp(line, "pasS"));
      od_disp_str("|");
      o.flags = OD_READ_ECHO;
      o.mask = '*';
      assert(od_read_prompt(line, sizeof(line), NULL, &o) == OD_READ_OK && !strcmp(line, "\202"));
      o.mask = 0;
      o.flags = OD_READ_UTF8;
      assert(od_read_prompt(line, 5, NULL, &o) == OD_READ_OK && !strcmp(line, "\360\237\224\221"));
      o.flags = OD_READ_ECHO | OD_READ_NEWLINE | OD_READ_DEFAULT;
      o.default_value = 'P';
      assert(od_read_prompt(line, 2, "PQ", &o) == OD_READ_OK && line[0] == 'P');
      o.flags = OD_READ_UTF8;
      assert(od_read_prompt(line, 5, "", &o) == OD_READ_OK && !strcmp(line, "\360\237\224\221"));
      o.flags = OD_READ_CP437_ONLY | OD_READ_ECHO;
      assert(od_read_prompt(line, 2, "", &o) == OD_READ_OK && (BYTE)line[0] == 0x82);
      o.flags = OD_READ_CP437_ONLY | OD_READ_CONTROLS;
      assert(od_read_prompt(line, 2, "", &o) == OD_READ_OK && line[0] == 8);
      o.flags = 0;
      assert(od_read_prompt(line, 2, "", &o) == OD_READ_OK && line[0] == 'a');
      assert(od_read_prompt(line, 2, "PQ", &o) == OD_READ_OK && line[0] == 'Q');
      o.cancel = 3;
      assert(od_read_prompt(line, sizeof(line), NULL, &o) == OD_READ_CANCELLED);
      o.cancel = '\r';
      assert(od_read_prompt(line, sizeof(line), NULL, &o) == OD_READ_CANCELLED);
      o.cancel = 0x1f511UL;
      assert(od_read_prompt(line, sizeof(line), NULL, &o) == OD_READ_CANCELLED);
   }
   if(!strcmp(scenario, "bitmap"))
   {
      tODBitmapMode mode = {32, 24, 0, 0, OD_BITMAP_INDEX8, 2};
      BYTE pixels[32 * 24] = {1};
      tODBitmapColor colors[2] = {{0,0,0}, {255,255,255}};
      tODBitmapFrame frame = {pixels, sizeof(pixels), 32, colors};
      tODBitmap *bitmap;
      tODBitmapEvent event;
      int result;
      assert(od_local_bitmap_open(&mode, &bitmap) == OD_BITMAP_OK);
      assert(od_local_bitmap_present(bitmap, &frame) == OD_BITMAP_OK);
      assert(od_local_bitmap_set_pointer_visible(bitmap, FALSE) == OD_BITMAP_OK);
      assert(od_local_bitmap_set_pointer_visible(bitmap, TRUE) == OD_BITMAP_OK);
      result = od_local_bitmap_wait(bitmap, &event, 0);
      assert(result == OD_BITMAP_OK || result == OD_BITMAP_TIMEOUT);
      od_local_bitmap_close(bitmap);
   }
   if(!strcmp(scenario, "chat"))
   {
      od_control.od_okaytopage = PAGE_DISABLE;
      assert(!od_can_page());
      od_control.od_okaytopage = PAGE_USE_HOURS;
      od_control.od_pageendmin = od_control.od_pagestartmin;
      assert(od_can_page());
      od_page();
      assert(!od_control.user_wantchat);
      {
         DWORD before = od_screen_generation(TRUE);
         od_chat();
         assert(before != od_screen_generation(TRUE));
      }
      assert(chat_steps == 2 && !od_control.od_chat_active);
   }
   if(!strcmp(scenario, "menu"))
   {
      assert(od_hotkey_menu("menu.asc", "Q", TRUE) == 'Q');
      assert(od_popup_menu(NULL, "^Alpha|^Beta", 1, 1, 0, MENU_NORMAL) == 2);
   }
   if(!strcmp(scenario, "screen"))
   {
      INT row, col;
      BYTE cells[4], original[4], local[4004];
      DWORD size;
      void *screen, *window;
      od_clr_scr();
      assert(od_save_screen(local) && od_restore_screen(local));
      assert(!od_try_set_cursor(41, 1) && od_control.od_error == ERR_NONE);
      assert(od_try_set_cursor(2, 1));
      od_disp_str("AB");
      od_get_cursor(&row, &col);
      assert(row == 2 && col == 3);
      assert(od_gettext(1, 2, 2, 2, original));
      assert(od_scroll(1, 1, 5, 4, 1, SCROLL_NORMAL));
      assert(od_gettext(1, 1, 2, 1, cells) && !memcmp(cells, original, 4));
      window = od_window_create(1, 1, 16, 7, "Box", 13, 14, 7, 0);
      assert(window && od_gettext(1, 1, 2, 1, cells) && cells[0] != 'A');
      assert(od_window_remove(window));
      assert(od_gettext(1, 1, 2, 1, cells) && !memcmp(cells, original, 4));
      assert(od_draw_box(2, 5, 10, 10));
      assert(od_puttext(91, 31, 92, 31, original));
      size = od_save_screen_size();
      screen = malloc(size);
      assert(screen && size > sizeof(local) && od_save_screen_ex(screen, size));
      od_set_cursor(31, 91);
      od_clr_line();
      assert(od_gettext(91, 31, 92, 31, cells) && cells[0] == ' ');
      {
         DWORD before = od_screen_generation(TRUE);
         assert(od_restore_screen_ex(screen, size));
         assert(before != od_screen_generation(TRUE));
      }
      free(screen);
      assert(od_gettext(91, 31, 92, 31, cells) && !memcmp(cells, original, 4));
   }
   if(!strcmp(scenario, "render"))
   {
      char cp[4], utf[6];
      BYTE cells[16];
      assert(od_cp437_to_unicode(0x82) == 0xe9 && od_unicode_to_cp437(0xe9) == 0x82);
      assert(od_unicode_to_cp437(0x96ea) == -1);
      assert(od_utf8_to_cp437(cp, sizeof(cp), "é雪", '?') == 2 && !strcmp(cp, "\x82?"));
      assert(od_cp437_to_utf8(utf, 2, cp) == 3 && !*utf);
      assert(od_cp437_to_utf8(utf, sizeof(utf), cp) == 3 && !strcmp(utf, "é?"));
      assert(od_color_config("bright red on blue") == 0x1c);
      od_clr_scr();
      od_printf("`bright red on blue`%d%%", 100);
      od_repeat('\x82', 2);
      od_putch('X');
      assert(od_gettext(1, 1, 7, 1, cells));
      assert(cells[6] == '%' && cells[7] == 0x1c && cells[8] == 0x82 && cells[12] == 'X');
      od_disp_emu("\x1b[3;", TRUE);
      od_emulate('2');
      od_disp_emu("HYZ", TRUE);
      assert(od_gettext(2, 3, 3, 3, cells) && cells[0] == 'Y' && cells[2] == 'Z');
   }
   if(!strcmp(scenario, "edit"))
   {
      char value[7] = "old";
      char text[128] = "";
      assert(od_edit_str(value, "??????", 3, 1, 7, 14, '*',
         EDIT_FLAG_EDIT_STRING | EDIT_FLAG_PASSWORD_MODE | EDIT_FLAG_ALLOW_CANCEL) == EDIT_RETURN_CANCEL);
      assert(!strcmp(value, "old"));
      assert(od_multiline_edit(text, sizeof(text), NULL) == OD_MULTIEDIT_SUCCESS);
      assert(!strcmp(text, "Yo"));
   }
   if(!strcmp(scenario, "legacy"))
      assert(!od_enable_unsolicited_output(TRUE));
   if(!strcmp(scenario, "events"))
   {
      tODInputEvent event;
      assert(od_get_input(&event, 1000, GETIN_UNICODE));
      assert(event.bFromRemote && event.EventType == EVENT_CHARACTER && event.dwCodePoint == 0x1f511);
      assert(od_get_input(&event, 1000, GETIN_UNICODE));
      assert(event.EventType == EVENT_EXTENDED_KEY && event.chKeyPress == OD_KEY_UP);
      assert(od_get_input(&event, 1000, GETIN_RAW));
      assert(event.EventType == EVENT_CHARACTER && event.chKeyPress == 0);
   }
   if(notify)
   {
      assert(od_carrier());
      fprintf(stderr, "@answer %c\n", od_get_answer("PQ"));
      od_notify_hangup();
   }
   if(!strcmp(scenario, "deadline"))
   {
      assert(od_set_door_messages(NULL,"Done!"));
      assert(od_set_door_deadline(0,0,0));
      assert(od_get_exit_info());
   }
   else if(!strcmp(scenario, "limit") || !strcmp(scenario, "hostcut"))
   {
      int limit = !strcmp(scenario, "limit");
      DWORD seconds;
      WORD ms;
      assert(od_get_time_budget(&seconds, NULL, NULL) == (limit ? OD_TIME_STARTUP : OD_TIME_HOST));
      assert(od_set_door_time_limit(10, 0));
      assert(od_clear_door_deadline());
      if(*policy)
      {
         assert(od_set_door_messages("5% left","Out!"));
         od_get_time(&seconds,&ms);
         assert(od_set_door_deadline(seconds+2,ms,1));
      }
      else assert(od_set_door_time_limit(limit ? 2 : 10, 1));
      DWORD sample;
      assert(od_get_time_budget(&seconds, &sample, &ms) == (limit ? OD_TIME_DOOR : OD_TIME_HOST));
      assert(ms < 1000);
      assert(seconds == (limit ? 2 : 1));
      assert(od_control.user_timelimit == (limit ? 20 : 1));
      if(limit) od_control.user_timelimit = 15;
      od_page();
      assert(od_get_exit_info());
      assert(!od_set_door_time_limit(0, 0));
   }
   else if(!strcmp(scenario, "idle") || !strcmp(scenario, "expired"))
   {
      assert(od_enable_unsolicited_output(FALSE));
      if(!strcmp(scenario, "idle"))
      {
         od_control.od_inactivity = 1;
         od_control.od_inactive_warning = 0;
         assert(od_reset_inactivity());
      }
      else
         od_control.user_timelimit = 0;
      assert(!od_get_key(TRUE));
      assert(od_get_exit_info());
   }
   else if(!strcmp(scenario, "poll-close"))
   {
      tODInputEvent event;
      int count = 0;
      while(!od_get_exit_info())
         if(od_poll_input(&event, GETIN_UNICODE, NULL, NULL))
         {
            assert(count < 2 && event.dwCodePoint == (count ? 27 : 'x'));
            ++count;
         }
      assert(count == 2);
   }
   else if(lost || notify || !strcmp(policy, "local-eof"))
   {
      while(!od_get_exit_info()) od_kernel();
      assert(!od_set_silent(FALSE));
   }
   else
   {
      if(!strcmp(scenario, "lines"))
      {
         od_input_str(first, 3, 32, 255);
         od_input_str(second, 3, 32, 255);
         od_input_str(number, 3, 32, 255);
         fprintf(stderr, "@lines %s|%s|%s\n", first, second, number);
      }
      if(!strcmp(scenario, "lf"))
      {
         od_input_str(first, 3, 32, 255);
         fprintf(stderr, "@lf %s\n", first);
      }
      answer = od_get_answer("PQ");
      fprintf(stderr, "@answer %c\n", answer);
      if(!strcmp(scenario, "telnet"))
      {
         BOOL rx, tx, reported;
         assert(od_get_telnet_binary(&rx, &tx, &reported) && rx && !tx && reported);
      }
      if(!strcmp(scenario, "gap")) od_control.user_timelimit = 15;
      if(registry)
      {
         assert(od_reserve_request("Players"));
         assert(od_reserve_wait(0) == OD_RESERVE_ACQUIRED);
         assert(od_reserve_end());
      }
      od_exit(0, FALSE);
   }
   assert(od_get_writeback_info(NULL, NULL, NULL) == ERR_NONE);
   assert(od_get_writeback_info(NULL,NULL,NULL) == ERR_NONE);
   info = od_get_exit_info();
   assert(info);
   if(lost)
   {
      assert(od_lock_file(LOCK_PATH("player.lck"), TRUE, 0, OD_LOCK_PORTABLE, &temp, NULL) == OD_RESERVE_PENDING);
      assert(od_lock_file(LOCK_PATH("game.lck"), FALSE, 250, OD_LOCK_PORTABLE, &temp, NULL) == OD_RESERVE_ACQUIRED);
      assert(od_unlock_file(temp) && od_unlock_file(other) && od_unlock_file(held));
   }
   fprintf(stderr, "@exit %d|%d|%d|%d|%d%d\n", info->reason, info->errorlevel,
      !!info->hangup, info->minutes_remaining, !!info->ansi, !!info->rip);
   return 0;
}
