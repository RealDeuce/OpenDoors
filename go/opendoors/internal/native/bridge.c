#include <stddef.h>
#include <stdio.h>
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
_Static_assert(sizeof(tODControl) == (sizeof(void *) == 8 ? 6194 : 5798)
    && offsetof(tODControl, od_error) == (sizeof(void *) == 8 ? 1991 : 1987)
    && offsetof(tODControl, od_before_exit) == (sizeof(void *) == 8 ? 5509 : 5409),
    "Windows control layout");
#else
_Static_assert(sizeof(void *) != 8 || (sizeof(tODControl) == 6144
    && offsetof(tODControl, od_error) == 1986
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

/* Only synchronous application-flow callbacks feed this queue. Never call Go,
 * run a nested native operation or keep a pointer into a caller's buffer. */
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

static void chat_start(void) { record_notice(OD_GO_CHAT_START, NULL); }
static void chat_end(void) { record_notice(OD_GO_CHAT_END, NULL); }
static void time_message(char *message) { record_notice(OD_GO_TIME, message); }

void odgo_drain(odgo_batch *out)
{
    *out = pending;
    pending.count = pending.dropped = 0;
}

static void before_exit(void)
{
    record_notice(OD_GO_EXIT, NULL);
    ended = 1;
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
    memcpy(control->info_path, cfg->path, strlen(cfg->path) + 1);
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
    control->od_error = 0;
    od_init();
    if (ended)
        return OD_GO_ENDED;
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

int odgo_close(int hangup)
{
    if (ended)
        return 0;
    control->od_error = 0;
    od_exit(0, hangup);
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
    user->utf8 = control->od_info_type == BBSDEVDRP;
    user->id = od_get_user_id();
    return ended ? OD_GO_ENDED : 0;
}

void odgo_get_system(odgo_system *system)
{
    COPY_FIELD(system->name, control->system_name);
    COPY_FIELD(system->sysop, control->sysop_name);
    system->node = control->od_node;
    system->utf8 = control->od_info_type == BBSDEVDRP;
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
