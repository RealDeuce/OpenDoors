#ifndef OD_GO_BRIDGE_H
#define OD_GO_BRIDGE_H

/* Keep native pointers, calling conventions and packed fields in C. */
enum { OD_GO_ENDED = -1, OD_GO_INVALID = -2 };
typedef struct {
    const char *program, *version, *path, *log_path, *registry;
    int notifications, local, silent, node, minutes, set_encoding, utf8;
    int set_binary, receive, transmit;
} odgo_config;

typedef struct {
    char name[37], alias[37], location[27];
    const char *id;
    int utf8, security;
} odgo_user;

typedef struct {
    char name[41], sysop[41];
    int utf8, node;
} odgo_system;

typedef struct {
    int columns, rows, ansi, rip, utf8;
} odgo_terminal;

enum { OD_GO_CHAT_START, OD_GO_CHAT_END, OD_GO_TIME, OD_GO_LOST, OD_GO_EXIT };
typedef struct {
    int kind;
    char message[161];
} odgo_notice;
typedef struct {
    odgo_notice entries[32];
    unsigned int count, dropped;
} odgo_batch;
void odgo_drain(odgo_batch *out);

void odgo_begin(void);
int odgo_result(void);
int odgo_boolean(int ok);
int odgo_in_callback(void);
int odgo_is_local(void);
int odgo_start(const odgo_config *cfg);
int odgo_initialize(const void *record);
void odgo_log_path(const char *path);
int odgo_log_open(void);
int odgo_get_user(odgo_user *user);
void odgo_get_system(odgo_system *system);
void odgo_get_terminal(odgo_terminal *term);
void odgo_get_inactivity(int *warning, int *timeout);
void odgo_set_inactivity(int warning, int timeout);
int odgo_minutes(void);
int odgo_set_minutes(int minutes);
int odgo_connection(int *local, int *carrier);
int odgo_flush(void);
int odgo_poll(void);
int odgo_close(int level, int hangup);

enum {
    HOOK_EXIT, HOOK_CHAT, HOOK_CHAT_END, HOOK_TIME, HOOK_SHELL, HOOK_SHELL_END,
    HOOK_KERNEL, HOOK_KEY, HOOK_HELP, HOOK_CONFIG, HOOK_MISSING, HOOK_LINE,
    HOOK_FLAG, HOOK_ARGUMENT, HOOK_USAGE, HOOK_HOT, HOOK_PERSONALITY
};
void odgo_hooks(unsigned mask, int config, int multiple, int personality, int log_enabled);
int odgo_hotkey(int key);
int odgo_personality(int slot, char *name, int first, int last);
#endif
