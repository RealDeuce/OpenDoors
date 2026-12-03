int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_getenv
#define UT_CUSTOM_MOCK_strcmp
#define UT_CUSTOM_MOCK_isatty
#define UT_CUSTOM_MOCK_tcgetattr
#define UT_CUSTOM_MOCK_pipe
#define UT_CUSTOM_MOCK_fcntl
#define UT_CUSTOM_MOCK_close
#define UT_CUSTOM_MOCK_ODUnixDisplayMemory
#define UT_CUSTOM_MOCK_mmap
#define UT_CUSTOM_MOCK_munmap
#define UT_CUSTOM_MOCK_ODUnixDisplaySpawn
#define UT_CUSTOM_MOCK_ODUnixDisplayHelperPath

static const char *ut_mode;
static const char *ut_path;
static int ut_terminal;
static int ut_input_terminal;
static int ut_terminal_error;
static int ut_interactive;
static const char *ut_effective_mode;
static int ut_succeeded;
static int ut_pipe_failure;
static int ut_reader_failure;
static int ut_writer_failure;
static int ut_allocation_failure;
static int ut_memory_dup_failure;
static int ut_mapping_failure;
static int ut_missing_executable;
static unsigned ut_helper_lookups;
static unsigned ut_pipes;
static unsigned ut_closes;
static unsigned ut_unmaps;
static tODUnixDisplayShared ut_shared;
static const char ut_sibling[] = "/door directory/opendoors-local-display";

char *utm_getenv(const char *name)
{
   return((char *)(strcmp(name, "OPENDOORS_LOCAL_DISPLAY") == 0
      ? ut_mode : ut_path));
}

int utm_strcmp(const char *left, const char *right) { return(strcmp(left, right)); }

int utm_ODUnixDisplayHelperPath(char *path)
{
   ++ut_helper_lookups;
   if(ut_missing_executable)
      return(0);
   memcpy(path, ut_sibling, sizeof(ut_sibling));
   return(1);
}

int utm_isatty(int fd)
{
   UT_ASSERT(fd == STDIN_FILENO || fd == STDOUT_FILENO);
   return(fd == STDIN_FILENO ? ut_input_terminal : ut_terminal);
}

int utm_tcgetattr(int fd, struct termios *attributes)
{
   UT_ASSERT_EQ_INT(STDIN_FILENO, fd);
   UT_ASSERT_EQ_PTR(&DisplayTerminal, attributes);
   return(ut_terminal_error ? -1 : 0);
}

int utm_pipe(int ends[2])
{
   ++ut_pipes;
   ends[0] = 3;
   ends[1] = 4;
   return(ut_pipe_failure ? -1 : 0);
}

int utm_fcntl(int fd, int command, ...)
{
   UT_ASSERT_EQ_INT(F_DUPFD_CLOEXEC, command);
   if(fd == 3)
      return(ut_reader_failure ? -1 : 5);
   if(fd == 4)
      return(ut_writer_failure ? -1 : 6);
   UT_ASSERT_EQ_INT(7, fd);
   return(ut_memory_dup_failure ? -1 : 8);
}

int utm_close(int fd)
{
   UT_ASSERT(fd == 3 || fd == 4 || fd == 5 || fd == 6 || fd == 7 || fd == 8);
   ++ut_closes;
   return(0);
}

int utm_ODUnixDisplayMemory(void) { return(ut_allocation_failure ? -1 : 7); }

void *utm_mmap(void *address, size_t length, int protection, int flags,
   int fd, off_t offset)
{
   UT_ASSERT_EQ_PTR(NULL, address);
   UT_ASSERT_EQ_UINT(sizeof(ut_shared), length);
   UT_ASSERT_EQ_INT(PROT_READ | PROT_WRITE, protection);
   UT_ASSERT_EQ_INT(MAP_SHARED, flags);
   UT_ASSERT_EQ_INT(8, fd);
   UT_ASSERT_EQ_INT(0, offset);
   return(ut_mapping_failure ? MAP_FAILED : &ut_shared);
}

int utm_munmap(void *mapping, size_t length)
{
   UT_ASSERT_EQ_PTR(&ut_shared, mapping);
   UT_ASSERT_EQ_UINT(sizeof(ut_shared), length);
   ++ut_unmaps;
   return(0);
}

pid_t utm_ODUnixDisplaySpawn(const char *path, const char *mode,
   int reader, int memory, int interactive)
{
   if(ut_path != NULL)
      UT_ASSERT_EQ_PTR(ut_path, path);
   else
      UT_ASSERT(strcmp(path, ut_sibling) == 0);
   UT_ASSERT(strcmp(ut_effective_mode != NULL ? ut_effective_mode : ut_mode, mode) == 0);
   UT_ASSERT_EQ_INT(ut_interactive, interactive);
   UT_ASSERT_EQ_INT(5, reader);
   UT_ASSERT_EQ_INT(8, memory);
   UT_ASSERT_EQ_UINT(2, atomic_load(&ut_shared.pending));
   return(ut_succeeded ? 19 : 0);
}

static void isolates_the_terminal_destination_and_cleans_up_failed_spawns(void)
{
   nDisplayPipe = -1;
   ut_mode = NULL;
   utt_ODUnixDisplayStart(0);
   ut_mode = "tty";
   od_control.od_com_method = COM_STDIO;
   ut_terminal = 1;
   utt_ODUnixDisplayStart(0);
   od_control.od_com_method = COM_SOCKET;
   ut_terminal = 0;
   utt_ODUnixDisplayStart(0);
   ut_terminal = 1;
   ut_path = "relative";
   utt_ODUnixDisplayStart(0);
   UT_ASSERT_EQ_UINT(0, ut_pipes);

   ut_path = "/opendoors-helper";
   ut_succeeded = 0;
   utt_ODUnixDisplayStart(0);
   UT_ASSERT_EQ_UINT(6, ut_closes);
   UT_ASSERT_EQ_UINT(1, ut_unmaps);
   UT_ASSERT_EQ_PTR(NULL, pDisplay);
   UT_ASSERT_EQ_INT(-1, nDisplayPipe);

   ut_succeeded = 1;
   utt_ODUnixDisplayStart(0);
   UT_ASSERT_EQ_INT(19, DisplayChild);
   UT_ASSERT_EQ_INT(0, bRestoreDisplayTerminal);

   ut_mode = "x11";
   od_control.od_com_method = COM_STDIO;
   utt_ODUnixDisplayStart(0);
   UT_ASSERT_EQ_INT(19, DisplayChild);
   UT_ASSERT_EQ_INT(6, nDisplayPipe);
   UT_ASSERT_EQ_PTR(&ut_shared, pDisplay);
   UT_ASSERT_EQ_UINT(0, nWriteSlot);
   UT_ASSERT_EQ_INT(0, bRestoreDisplayTerminal);
   UT_ASSERT_EQ_UINT(0, ut_helper_lookups);
}

static void checks_backend_choices_and_closes_descriptors_on_errors(void)
{
   static const char *modes[] = {"window", "x11", "wayland", "quartz"};
   unsigned index;
   nDisplayPipe = -1;
   DisplayChild = 0;
   pDisplay = NULL;
   ut_succeeded = 0;
   ut_path = NULL;
   ut_pipes = 0;
   ut_mode = "invalid";
   utt_ODUnixDisplayStart(0);
   UT_ASSERT_EQ_UINT(0, ut_pipes);
   ut_missing_executable = 1;
   ut_mode = "window";
   utt_ODUnixDisplayStart(0);
   UT_ASSERT_EQ_UINT(0, ut_pipes);
   ut_missing_executable = 0;
   for(index = 0; index < sizeof(modes) / sizeof(modes[0]); ++index)
   {
      ut_mode = modes[index];
      utt_ODUnixDisplayStart(0);
   }
   UT_ASSERT_EQ_UINT(4, ut_pipes);

   ut_pipe_failure = 1;
   utt_ODUnixDisplayStart(0);
   ut_pipe_failure = 0;
   ut_reader_failure = 1;
   utt_ODUnixDisplayStart(0);
   ut_reader_failure = 0;
   ut_writer_failure = 1;
   utt_ODUnixDisplayStart(0);
   ut_writer_failure = 0;
   ut_allocation_failure = 1;
   utt_ODUnixDisplayStart(0);
   ut_allocation_failure = 0;
   ut_memory_dup_failure = 1;
   utt_ODUnixDisplayStart(0);
   ut_memory_dup_failure = 0;
   ut_mapping_failure = 1;
   utt_ODUnixDisplayStart(0);
   ut_mapping_failure = 0;
   UT_ASSERT_EQ_INT(-1, nDisplayPipe);
   UT_ASSERT_EQ_INT(0, DisplayChild);
   UT_ASSERT_EQ_PTR(NULL, pDisplay);
}

static void uses_the_local_tty_only_with_both_terminal_descriptors(void)
{
   nDisplayPipe = -1;
   ut_succeeded = 0;
   ut_pipes = 0;
   ut_interactive = 1;
   ut_mode = "tty";
   ut_path = NULL;
   ut_input_terminal = 0;
   ut_terminal = 1;
   utt_ODUnixDisplayStart(1);
   UT_ASSERT_EQ_UINT(0, ut_pipes);

   ut_mode = NULL;
   ut_effective_mode = "window";
   utt_ODUnixDisplayStart(1);
   UT_ASSERT_EQ_UINT(1, ut_pipes);
   ut_input_terminal = 1;
   ut_terminal = 0;
   utt_ODUnixDisplayStart(1);
   UT_ASSERT_EQ_UINT(2, ut_pipes);

   ut_terminal = 1;
   ut_effective_mode = "tty";
   ut_terminal_error = 1;
   utt_ODUnixDisplayStart(1);
   UT_ASSERT_EQ_UINT(2, ut_pipes);
   ut_terminal_error = 0;
   ut_succeeded = 1;
   utt_ODUnixDisplayStart(1);
   UT_ASSERT_EQ_UINT(3, ut_pipes);
   UT_ASSERT_EQ_INT(1, bRestoreDisplayTerminal);
}

static const UTTestCase ut_cases[] = {
   {"isolated destinations", isolates_the_terminal_destination_and_cleans_up_failed_spawns},
   {"backend and descriptor failures", checks_backend_choices_and_closes_descriptors_on_errors},
   {"interactive terminal", uses_the_local_tty_only_with_both_terminal_descriptors}
};
