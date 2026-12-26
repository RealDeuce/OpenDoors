#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <OpenDoor.h>
#include "bridge.h"

#if OD_VERSION < 0x640 || OD_VERSION >= 0x650
#error OpenDoors headers must match the 6.4 ABI (OD_VERSION)
#endif

/* The public control block is packed only on Windows. Check the beginning,
 * middle and callback area before accessing fields in an installed SDK. */
_Static_assert(sizeof(DWORD_PTR) == sizeof(void *), "handle width");
_Static_assert(sizeof(((tODControl *)0)->info_path) == 60, "info_path layout");
#ifdef ODPLAT_WIN32
_Static_assert(sizeof(tODControl) == (sizeof(void *) == 8 ? 6192 : 5796)
    && offsetof(tODControl, od_error) == (sizeof(void *) == 8 ? 1989 : 1985)
    && offsetof(tODControl, od_before_exit) == (sizeof(void *) == 8 ? 5507 : 5407),
    "Windows control layout");
#else
_Static_assert(sizeof(void *) != 8 || (sizeof(tODControl) == 6144
    && offsetof(tODControl, od_error) == 1990
    && offsetof(tODControl, od_before_exit) == 5464), "Unix control layout");
#endif

/* Older 6.3 SDKs lack some of the transport API. Require declarations
 * and linker references even in applications that never send bytes.
 * Preserve each function's type and Windows calling convention. */
#define REQUIRE_API(name) do { \
    __typeof__(&(name)) volatile address = &(name); \
    (void)address; \
} while (0)

/* The application flow serializes every call. The V6 pre-exit callback
 * runs synchronously on that flow, even during a nested kernel exit. */
static tODControl *control;
static int ended;

/* Only synchronous application-flow callbacks feed this queue. Hooks run
 * separately and never retain a pointer into a caller's buffer. */
static odgo_batch pending;
static int notifications;
static int lost;

static void record_notice(int kind, const char *message)
{
    odgo_notice *entry;
    size_t i;
    if (!notifications)
        return;
    if (pending.count == sizeof(pending.entries) / sizeof(pending.entries[0])) {
        ++pending.dropped;
        return;
    }
    entry = &pending.entries[pending.count++];
    entry->kind = kind;
    for (i = 0; i + 1 < sizeof(entry->message) && message && message[i]; ++i)
        entry->message[i] = message[i];
    entry->message[i] = 0;
}

extern int odgo_hook(int kind, int value, char *first, char *second);

/* A cgo callback returns on the thread that entered Go. Mark just that
 * native stack so unrelated goroutines still queue behind the active call. */
static _Thread_local unsigned callback_depth;
int odgo_in_callback(void) { return callback_depth != 0; }

static int invoke_hook(int kind, int value, char *first, char *second)
{
    int result;
    ++callback_depth;
    result = odgo_hook(kind, value, first, second);
    --callback_depth;
    return result;
}
static unsigned hooks;
#define HAS_HOOK(kind) (hooks & (1u << (kind)))
#define CALL(kind) invoke_hook(kind, 0, NULL, NULL)

static void chat_start(void)
{
    record_notice(OD_GO_CHAT_START, NULL);
    if (HAS_HOOK(HOOK_CHAT) && !CALL(HOOK_CHAT))
        control->od_chat_active = FALSE;
}
static void chat_end(void)
{
    record_notice(OD_GO_CHAT_END, NULL);
    if (HAS_HOOK(HOOK_CHAT_END)) CALL(HOOK_CHAT_END);
}
static void time_message(char *message)
{
    record_notice(OD_GO_TIME, message);
    if (HAS_HOOK(HOOK_TIME)) invoke_hook(HOOK_TIME, 0, message, NULL);
}

void odgo_drain(odgo_batch *out)
{
    *out = pending;
    pending.count = pending.dropped = 0;
}

static void before_exit(void)
{
    record_notice(OD_GO_EXIT, NULL);
    ended = 1;
    if (HAS_HOOK(HOOK_EXIT)) CALL(HOOK_EXIT);
}

/* Clear stale diagnostics immediately before a checked operation. */
void odgo_begin(void)
{
    control->od_error = 0;
}

int odgo_result(void)
{
    return ended ? OD_GO_ENDED : control->od_error;
}

int odgo_is_local(void)
{
    return control->od_force_local || control->baud == 0;
}

int odgo_boolean(int ok)
{
    if (ended)
        return OD_GO_ENDED;
    if (ok)
        return 0;
    return control->od_error ? control->od_error : ERR_GENERALFAILURE;
}

int odgo_start(const odgo_config *cfg)
{
    REQUIRE_API(od_set_dropfile_path);
    REQUIRE_API(od_get_dropfile_path);
    REQUIRE_API(od_set_overrides);
    REQUIRE_API(od_get_exit_info);
    REQUIRE_API(od_set_silent);
    REQUIRE_API(od_set_door_time_limit);
    REQUIRE_API(od_is_stream_socket);
    REQUIRE_API(od_can_page);
    REQUIRE_API(od_page_chunk);
    REQUIRE_API(od_select);
    REQUIRE_API(od_pause);
    REQUIRE_API(od_poll_input);
    REQUIRE_API(od_canvas_present);
    REQUIRE_API(od_canvas_present_at);
    REQUIRE_API(od_canvas_capabilities);
    REQUIRE_API(od_canvas_invalidate);
    REQUIRE_API(od_canvas_put);
    REQUIRE_API(od_canvas_free);
    REQUIRE_API(od_canvas_create);
    REQUIRE_API(od_terminal_poll);
    REQUIRE_API(od_terminal_size);
    REQUIRE_API(od_terminal_close);
    REQUIRE_API(od_terminal_open);
    REQUIRE_API(od_lock_file_ex);
    REQUIRE_API(od_screen_generation);
    REQUIRE_API(od_physical_size);
    REQUIRE_API(od_select_page);
    REQUIRE_API(od_fit_utf8);
    REQUIRE_API(od_print_batch);
    REQUIRE_API(od_finish_page);
    REQUIRE_API(od_effective_time);
    REQUIRE_API(od_sample_time);
    REQUIRE_API(od_set_door_messages);
    REQUIRE_API(od_clear_door_deadline);
    REQUIRE_API(od_set_door_deadline);
    REQUIRE_API(od_get_input_time);
    REQUIRE_API(od_get_geometry);
    REQUIRE_API(od_terminal_fits);
    REQUIRE_API(od_display_name);
    REQUIRE_API(od_fit_text);
    REQUIRE_API(od_write_literal);
    REQUIRE_API(od_supports_cursor);
    REQUIRE_API(od_supports_color);
    REQUIRE_API(od_init_from);
    REQUIRE_API(od_free_dropfile);
    REQUIRE_API(od_inspect_dropfile);
    REQUIRE_API(od_get_dropfile_source);
    REQUIRE_API(od_get_dropfile_transport);
    REQUIRE_API(od_try_set_cursor);
    REQUIRE_API(od_inspect_dropfile_ex);
    REQUIRE_API(od_unlock_file);
    REQUIRE_API(od_lock_file);
    REQUIRE_API(od_read_integer);
    REQUIRE_API(od_read_integer_styled);
    REQUIRE_API(od_read_prompt);
    REQUIRE_API(od_send);
    REQUIRE_API(od_reset_inactivity);
    REQUIRE_API(od_enable_unsolicited_output);
    REQUIRE_API(od_set_telnet_binary_fallback);
    REQUIRE_API(od_get_telnet_binary);

    control = od_control_get();
    if (control == NULL)
        return OD_GO_ENDED;
    control->od_errorlevel[ERRORLEVEL_CRITICAL] = 1;
    control->od_noexit = TRUE;
    control->od_before_exit = before_exit;
    notifications = cfg->notifications;
    if (notifications) {
        control->od_cbefore_chat = chat_start;
        control->od_cafter_chat = chat_end;
        control->od_time_msg_func = time_message;
    }
    /* Validation bounds the encoded fields. Copy them before returning
     * to Go, including the terminating NUL. The registry setter copies. */
    memcpy(control->od_prog_name, cfg->program, strlen(cfg->program) + 1);
    memcpy(control->od_prog_version, cfg->version, strlen(cfg->version) + 1);
    if (!od_set_dropfile_path(cfg->path))
        return odgo_boolean(0);
    if (*cfg->log_path)
        memcpy(control->od_logfile_name, cfg->log_path, strlen(cfg->log_path) + 1);
    control->od_maxtime = cfg->minutes;
    if (cfg->node)
        control->od_node = cfg->node;
    if (cfg->set_encoding)
        control->od_cp437_to_utf8_out = cfg->utf8;
    control->od_error = 0;
    if (cfg->set_binary && !od_set_telnet_binary_fallback(cfg->receive, cfg->transmit))
        return odgo_boolean(0);
    if (*cfg->registry && !od_reserve_configure(cfg->registry))
        return odgo_boolean(0);
    if (cfg->local) {
        /* Skipping the drop file also skips V6's forced local defaults. */
        control->od_force_local = TRUE;
        control->od_disable |= DIS_INFOFILE;
#ifdef ODPLAT_NIX
        control->baud = 1;
#endif
        control->user_ansi = TRUE;
        control->user_timelimit = 60;
    }
    if (cfg->silent) {
        control->od_silent_mode = TRUE;
        control->od_disable |= DIS_NAME_PROMPT;
    }
    return 0;
}

int odgo_initialize(const void *record)
{
    control->od_error = 0;
    if (record) od_init_from(record);
    else od_init();
    if (ended)
        return OD_GO_ENDED;
    /* Leave the wire bytes for the Go input decoder. */
    od_set_input_utf8(FALSE);
    return control->od_error == ERR_GENERALFAILURE ? ERR_GENERALFAILURE : 0;
}

int odgo_poll(void)
{
    od_kernel();
    return ended ? OD_GO_ENDED : 0;
}

/* With piped stdin V6 leaves C stdout buffered. Go process exit does
 * not run the C library's exit handlers. Flush prompts before waits
 * and preserve the last display update at returning shutdown. */
int odgo_flush(void)
{
#ifdef ODPLAT_NIX
    if (control->od_com_method == COM_STDIO && fflush(stdout) != 0)
        return ERR_GENERALFAILURE;
#endif
    return 0;
}

int odgo_close(int level, int hangup)
{
    if (ended)
        return 0;
    control->od_error = 0;
    od_exit(level, hangup);
    if (odgo_flush() != 0 && !control->od_error)
        return ERR_GENERALFAILURE;
    return control->od_error;
}

int odgo_log_open(void)
{
    control->od_error = 0;
    return odgo_boolean(od_log_open());
}

/* A full native array need not have a terminator. Each destination
 * includes one additional byte for a bounded C string. */
#define COPY_FIELD(dst, src) do { \
    _Static_assert(sizeof(dst) == sizeof(src) + 1, "caller field layout"); \
    memcpy(dst, src, sizeof(src)); \
    (dst)[sizeof(src)] = 0; \
} while (0)

int odgo_get_user(odgo_user *user)
{
    COPY_FIELD(user->name, control->user_name);
    COPY_FIELD(user->alias, control->user_handle);
    COPY_FIELD(user->location, control->user_location);
    user->security = control->user_security;
    user->utf8 = control->od_info_type == BBSDEVDRP || control->od_info_type == DOORDROPINI;
    user->id = od_get_user_id();
    return ended ? OD_GO_ENDED : 0;
}

void odgo_get_system(odgo_system *system)
{
    COPY_FIELD(system->name, control->system_name);
    COPY_FIELD(system->sysop, control->sysop_name);
    system->node = control->od_node;
    system->utf8 = control->od_info_type == BBSDEVDRP || control->od_info_type == DOORDROPINI;
}

void odgo_get_terminal(odgo_terminal *term)
{
    term->columns = control->user_screenwidth;
    term->rows = control->user_screen_length;
    term->ansi = control->user_ansi;
    term->rip = control->user_rip;
    term->utf8 = control->od_cp437_to_utf8_out;
}

void odgo_get_inactivity(int *warning, int *timeout)
{
    *warning = control->od_inactive_warning;
    *timeout = control->od_inactivity;
}

void odgo_set_inactivity(int warning, int timeout)
{
    static char message[] = "\r\nInactivity warning. Press a key to continue.\r\n";
    control->od_inactive_warning = warning;
    control->od_inactivity = timeout;
    control->od_inactivity_warning = message;
}

int odgo_minutes(void)
{
    return control->user_timelimit;
}

int odgo_set_minutes(int minutes)
{
    /* Reserve space for the minutes restored on a legacy drop file rewrite. */
    if (minutes < 0 || minutes >= 32767 ||
        minutes + control->od_maxtime_deduction > 32767)
        return OD_GO_INVALID;
    control->user_timelimit = minutes;
    return 0;
}

int odgo_connection(int *local, int *carrier)
{
    *local = odgo_is_local();
    if (*local)
        return 0;
    control->od_error = 0;
    *carrier = od_carrier();
    if (ended)
        return OD_GO_ENDED;
    if (*carrier)
        lost = 0;
    else if (!control->od_error && !lost) {
        record_notice(OD_GO_LOST, NULL);
        lost = 1;
    }
    return *carrier ? 0 : control->od_error;
}

extern int odgo_menu(void);

static tODEditMenuResult editor_menu(void *unused)
{
    tODEditMenuResult result;
    (void)unused;
    ++callback_depth;
    result = (tODEditMenuResult)odgo_menu();
    --callback_depth;
    return result;
}

static void *grow_text(void *original, UINT size)
{
    return realloc(original, size);
}

void odgo_options(tODEditOptions *opts, int menu, int grow)
{
    if (menu) opts->pfMenuCallback = editor_menu;
    if (grow) opts->pfBufferRealloc = grow_text;
}

void odgo_log_path(const char *path)
{
    memcpy(control->od_logfile_name, path, strlen(path)+1);
}

static void before_shell(void) { CALL(HOOK_SHELL); }
static void after_shell(void) { CALL(HOOK_SHELL_END); }
static void kernel_tick(void) { CALL(HOOK_KERNEL); }
static void local_key(INT16 key) { invoke_hook(HOOK_KEY, key, NULL, NULL); }
static void help_command(void) { CALL(HOOK_HELP); }
static void config_command(void) { CALL(HOOK_CONFIG); }
static void missing_file(void) { if (CALL(HOOK_MISSING)) control->od_force_local = TRUE; }
static void config_line(char *k, char *v) { invoke_hook(HOOK_LINE, 0, k, v); }
static BOOL flag_argument(const char *k) { return invoke_hook(HOOK_FLAG, 0, (char *)k, NULL); }
static void argument(char *k, char *v) { invoke_hook(HOOK_ARGUMENT, 0, k, v); }
static void usage(void) { CALL(HOOK_USAGE); }
static void hot_key(void) { invoke_hook(HOOK_HOT, control->od_last_hot, NULL, NULL); }

int odgo_hotkey(int key)
{
    int i = control->od_num_keys;
    if (i >= 16) return ERR_LIMIT;
    control->od_hot_key[i] = (INT16)key;
    control->od_hot_function[i] = hot_key;
    ++control->od_num_keys;
    return 0;
}

/* Personality callbacks have no context argument. The five builtins leave
 * seven slots, each with its own stable C entry point. */
#define PERSONALITY(i) static void personality_##i(BYTE op) { \
    invoke_hook(HOOK_PERSONALITY, (i)*256 + op, NULL, NULL); }
PERSONALITY(0)
PERSONALITY(1)
PERSONALITY(2)
PERSONALITY(3)
PERSONALITY(4)
PERSONALITY(5)
PERSONALITY(6)
PERSONALITY(7) /* The default callback is independent of named slots. */

int odgo_personality(int slot, char *name, int first, int last)
{
    static void (*const callbacks[])(BYTE) = {
        personality_0, personality_1, personality_2, personality_3,
        personality_4, personality_5, personality_6
    };
    odgo_begin();
    return odgo_boolean(od_add_personality(name, first, last,
        (OD_PERSONALITY_PROC *)callbacks[slot]));
}

void odgo_hooks(unsigned mask, int config, int multiple, int personality, int log_enabled)
{
    hooks = mask;
    if (config) control->od_config_file = INCLUDE_CONFIG_FILE;
    if (multiple) control->od_mps = INCLUDE_MPS;
    if (log_enabled) control->od_logfile = INCLUDE_LOGFILE;
    switch (personality) {
    case 1: control->od_default_personality = pdef_opendoors; break;
    case 2: control->od_default_personality = pdef_od_onerow; break;
    case 3: control->od_default_personality = pdef_pcboard; break;
    case 4: control->od_default_personality = pdef_ra; break;
    case 5: control->od_default_personality = pdef_wildcat; break;
    case 6: control->od_default_personality = personality_7; break;
    }
    if (HAS_HOOK(HOOK_CHAT)) control->od_cbefore_chat = chat_start;
    if (HAS_HOOK(HOOK_CHAT_END)) control->od_cafter_chat = chat_end;
    if (HAS_HOOK(HOOK_TIME)) control->od_time_msg_func = time_message;
    if (HAS_HOOK(HOOK_SHELL)) control->od_cbefore_shell = before_shell;
    if (HAS_HOOK(HOOK_SHELL_END)) control->od_cafter_shell = after_shell;
    if (HAS_HOOK(HOOK_KERNEL)) control->od_ker_exec = kernel_tick;
    if (HAS_HOOK(HOOK_KEY)) control->od_local_input = local_key;
    if (HAS_HOOK(HOOK_HELP)) control->od_help_callback = help_command;
    if (HAS_HOOK(HOOK_CONFIG)) control->od_config_callback = config_command;
    if (HAS_HOOK(HOOK_MISSING)) control->od_no_file_func = missing_file;
    if (HAS_HOOK(HOOK_LINE)) control->od_config_function = config_line;
    if (HAS_HOOK(HOOK_FLAG)) control->od_cmd_line_flag_handler = flag_argument;
    if (HAS_HOOK(HOOK_ARGUMENT)) control->od_cmd_line_handler = argument;
    if (HAS_HOOK(HOOK_USAGE)) control->od_cmd_line_help_func = usage;
}

/* Keep the saved address for releasing owned prompt strings after od_exit.
 * od_control_get() itself no longer accepts calls then. */
tODControl *odgo_control(void)
{
    return control;
}
