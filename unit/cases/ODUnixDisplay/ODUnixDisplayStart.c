int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_getenv
#define UT_CUSTOM_MOCK_strcmp
#define UT_CUSTOM_MOCK_isatty
#define UT_CUSTOM_MOCK_pipe
#define UT_CUSTOM_MOCK_fcntl
#define UT_CUSTOM_MOCK_close
#define UT_CUSTOM_MOCK_ODUnixDisplayMemory
#define UT_CUSTOM_MOCK_mmap
#define UT_CUSTOM_MOCK_munmap
#define UT_CUSTOM_MOCK_ODUnixDisplaySpawn

static const char *ut_mode;
static const char *ut_path;
static int ut_terminal;
static int ut_succeeded;
static int ut_pipe_failure;
static int ut_reader_failure;
static int ut_writer_failure;
static int ut_allocation_failure;
static int ut_memory_dup_failure;
static int ut_mapping_failure;
static unsigned ut_pipes;
static unsigned ut_closes;
static unsigned ut_unmaps;
static tODUnixDisplayShared ut_shared;

char *utm_getenv(const char *name)
{
   return((char *)(strcmp(name, "OPENDOORS_LOCAL_DISPLAY") == 0
      ? ut_mode : ut_path));
}

int utm_strcmp(const char *left, const char *right) { return(strcmp(left, right)); }

int utm_isatty(int fd)
{
   UT_ASSERT_EQ_INT(STDOUT_FILENO, fd);
   return(ut_terminal);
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
   int reader, int memory)
{
   if(ut_path != NULL)
      UT_ASSERT_EQ_PTR(ut_path, path);
   else
      UT_ASSERT(strcmp(path, OD_UNIX_DISPLAY_HELPER) == 0);
   UT_ASSERT_EQ_PTR(ut_mode, mode);
   UT_ASSERT_EQ_INT(5, reader);
   UT_ASSERT_EQ_INT(8, memory);
   UT_ASSERT_EQ_UINT(2, atomic_load(&ut_shared.pending));
   return(ut_succeeded ? 19 : 0);
}

static void isolates_the_terminal_destination_and_cleans_up_failed_spawns(void)
{
   nDisplayPipe = -1;
   ut_mode = NULL;
   utt_ODUnixDisplayStart();
   ut_mode = "tty";
   od_control.od_com_method = COM_STDIO;
   utt_ODUnixDisplayStart();
   od_control.od_com_method = COM_SOCKET;
   ut_terminal = 0;
   utt_ODUnixDisplayStart();
   ut_terminal = 1;
   ut_path = "relative";
   utt_ODUnixDisplayStart();
   UT_ASSERT_EQ_UINT(0, ut_pipes);

   ut_path = "/opendoors-helper";
   ut_succeeded = 0;
   utt_ODUnixDisplayStart();
   UT_ASSERT_EQ_UINT(6, ut_closes);
   UT_ASSERT_EQ_UINT(1, ut_unmaps);
   UT_ASSERT_EQ_PTR(NULL, pDisplay);
   UT_ASSERT_EQ_INT(-1, nDisplayPipe);

   ut_succeeded = 1;
   ut_mode = "x11";
   od_control.od_com_method = COM_STDIO;
   utt_ODUnixDisplayStart();
   UT_ASSERT_EQ_INT(19, DisplayChild);
   UT_ASSERT_EQ_INT(6, nDisplayPipe);
   UT_ASSERT_EQ_PTR(&ut_shared, pDisplay);
   UT_ASSERT_EQ_UINT(0, nWriteSlot);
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
   utt_ODUnixDisplayStart();
   UT_ASSERT_EQ_UINT(0, ut_pipes);
   for(index = 0; index < sizeof(modes) / sizeof(modes[0]); ++index)
   {
      ut_mode = modes[index];
      utt_ODUnixDisplayStart();
   }
   UT_ASSERT_EQ_UINT(4, ut_pipes);

   ut_pipe_failure = 1;
   utt_ODUnixDisplayStart();
   ut_pipe_failure = 0;
   ut_reader_failure = 1;
   utt_ODUnixDisplayStart();
   ut_reader_failure = 0;
   ut_writer_failure = 1;
   utt_ODUnixDisplayStart();
   ut_writer_failure = 0;
   ut_allocation_failure = 1;
   utt_ODUnixDisplayStart();
   ut_allocation_failure = 0;
   ut_memory_dup_failure = 1;
   utt_ODUnixDisplayStart();
   ut_memory_dup_failure = 0;
   ut_mapping_failure = 1;
   utt_ODUnixDisplayStart();
   ut_mapping_failure = 0;
   UT_ASSERT_EQ_INT(-1, nDisplayPipe);
   UT_ASSERT_EQ_INT(0, DisplayChild);
   UT_ASSERT_EQ_PTR(NULL, pDisplay);
}

static const UTTestCase ut_cases[] = {
   {"isolated destinations", isolates_the_terminal_destination_and_cleans_up_failed_spawns},
   {"backend and descriptor failures", checks_backend_choices_and_closes_descriptors_on_errors}
};
