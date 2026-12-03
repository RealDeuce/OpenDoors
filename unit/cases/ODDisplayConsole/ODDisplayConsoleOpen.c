int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_st_console_create
#define UT_CUSTOM_MOCK_st_console_register_static_font
#define UT_CUSTOM_MOCK_st_console_destroy
#define UT_CUSTOM_MOCK_st_console_set_title
#define UT_CUSTOM_MOCK_getenv

static st_console_t *const ut_console = (st_console_t *)1;
static enum st_console_backend ut_backend;
static int ut_output_only, ut_create_error, ut_font_error;
static uint16_t ut_font_id;
static unsigned ut_titles, ut_destroyed;
static unsigned ut_creates;
static const char *ut_wayland_display, *ut_wayland_socket, *ut_runtime_dir;

char *utm_getenv(const char *name)
{
   if(strcmp(name, "WAYLAND_DISPLAY") == 0)
      return((char *)ut_wayland_display);
   if(strcmp(name, "WAYLAND_SOCKET") == 0)
      return((char *)ut_wayland_socket);
   UT_ASSERT(strcmp(name, "XDG_RUNTIME_DIR") == 0);
   return((char *)ut_runtime_dir);
}

int utm_st_console_create(st_console_t **console, const struct st_console_display_config *display,
   const struct st_console_config *config)
{
   ++ut_creates;
   UT_ASSERT_EQ_INT(ut_backend, display->backend);
   UT_ASSERT_EQ_INT(ut_output_only, display->ansi_io != NULL);
   if(ut_output_only)
   {
      UT_ASSERT(display->ansi_io->write != NULL);
      UT_ASSERT_EQ_PTR(stdout, display->ansi_io->context);
   }
   UT_ASSERT_EQ_UINT(80, config->columns);
   UT_ASSERT_EQ_UINT(25, config->rows);
   UT_ASSERT_EQ_UINT(8, config->cell_width);
   UT_ASSERT_EQ_UINT(16, config->cell_height);
   *console = ut_console;
   return(ut_create_error);
}

int utm_st_console_register_static_font(st_console_t *console, const struct st_console_font *font,
   uint16_t *id)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT_EQ_UINT(256, font->glyph_count);
   UT_ASSERT_EQ_UINT(256 * 16, font->bitmap_size);
   UT_ASSERT_EQ_UINT(16, font->glyph_stride);
   *id = ut_font_id;
   return(ut_font_error);
}

void utm_st_console_destroy(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   ++ut_destroyed;
}

int utm_st_console_set_title(st_console_t *console, const char *title)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT(strcmp("OpenDoors", title) == 0);
   ++ut_titles;
   return(0);
}

static void selects_keyboard_access_and_initializes_the_font(void)
{
   ut_backend = ST_CONSOLE_BACKEND_ANSI;
   UT_ASSERT_EQ_PTR(ut_console, utt_ODDisplayConsoleOpen(kODDisplayTTY, 1));
   ut_output_only = 1;
   UT_ASSERT_EQ_PTR(ut_console, utt_ODDisplayConsoleOpen(kODDisplayTTY, 0));
   UT_ASSERT_EQ_UINT(0, ut_titles);

   ut_output_only = 0;
   ut_backend = ST_CONSOLE_BACKEND_X11;
   UT_ASSERT_EQ_PTR(ut_console, utt_ODDisplayConsoleOpen(kODDisplayX11, 0));
   UT_ASSERT_EQ_UINT(1, ut_titles);
}

static void destroys_consoles_after_font_failures(void)
{
   ut_backend = ST_CONSOLE_BACKEND_SDL;
   ut_create_error = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplaySDL, 1));
   UT_ASSERT_EQ_UINT(0, ut_destroyed);
   ut_create_error = 0;
   ut_font_error = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplaySDL, 1));
   ut_font_error = 0;
   ut_font_id = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplaySDL, 1));
   UT_ASSERT_EQ_UINT(2, ut_destroyed);
}

static void only_probes_wayland_when_a_compositor_socket_can_be_named(void)
{
   ut_creates = 0;
   ut_backend = ST_CONSOLE_BACKEND_WAYLAND;
   ut_font_id = 0;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0));
   ut_wayland_display = "wayland-1";
   ut_runtime_dir = "";
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0));
   UT_ASSERT_EQ_UINT(0, ut_creates);

   ut_runtime_dir = "/run/user/1000";
   ut_wayland_display = NULL;
   UT_ASSERT_EQ_PTR(ut_console, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0));
   ut_runtime_dir = NULL;
   ut_wayland_display = "/tmp/door-wayland";
   UT_ASSERT_EQ_PTR(ut_console, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0));
   ut_wayland_display = NULL;
   ut_wayland_socket = "5";
   UT_ASSERT_EQ_PTR(ut_console, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0));
   UT_ASSERT_EQ_UINT(3, ut_creates);
}

static const UTTestCase ut_cases[] = {
   {"console setup", selects_keyboard_access_and_initializes_the_font},
   {"failed setup", destroys_consoles_after_font_failures},
   {"Wayland socket discovery", only_probes_wayland_when_a_compositor_socket_can_be_named}
};
