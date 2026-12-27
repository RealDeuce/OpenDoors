#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "test_support.h"
#ifdef ODPLAT_NIX
#include <sys/file.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#endif

#ifdef ODPLAT_WIN32
static const wchar_t *path_native = L"Lock-\x03a9";

/* A separate Win32 participant, independent of the library's ticket list. */
static int peer(const char *name)
{
   OVERLAPPED offset = {0};
   HANDLE ready = OpenEventA(EVENT_MODIFY_STATE, FALSE, name);
   HANDLE file = CreateFileW(path_native, GENERIC_READ|GENERIC_WRITE,
      FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
   OD_TEST_CHECK(ready && file != INVALID_HANDLE_VALUE);
   OD_TEST_CHECK(!LockFile(file, 0, 0, 1, 0));
   OD_TEST_CHECK(LockFileEx(file, LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &offset));
   OD_TEST_CHECK(SetEvent(ready));
   Sleep(15000);
   return 1;
}
#endif

static int native_lock(void)
{
   tODFileLock *reader, *writer;
   tODLockError reason;
#ifdef ODPLAT_NIX
#ifdef __APPLE__
   /* APFS requires a well-formed UTF-8 filename. */
   const char *path = "Lock-\xce\xa9";
#else
   const char *path = "Lock-\xff";
#endif
   int pipefd[2], status;
   pid_t child;
   char signal_byte;
   OD_TEST_CHECK(od_lock_file("missing/path", TRUE, 0, OD_LOCK_PORTABLE,
      &reader, &reason)==OD_RESERVE_ERROR);
   OD_TEST_CHECK(reason.code==ENOENT && !strcmp(reason.operation,"open"));
   OD_TEST_CHECK(od_lock_file(path,TRUE,0,OD_LOCK_NATIVE,&reader,&reason)==OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(pipe(pipefd)==0);
   child=fork();
   OD_TEST_CHECK(child>=0);
   if(!child)
   {
      int fd=open(path,O_RDWR);
      if(fd<0 || flock(fd,LOCK_EX|LOCK_NB)==0 || errno!=EWOULDBLOCK) _exit(1);
      if(flock(fd,LOCK_SH|LOCK_NB)!=0) _exit(2);
      if(write(pipefd[1],"R",1)!=1) _exit(3);
      _exit(0);
   }
   close(pipefd[1]);
   OD_TEST_CHECK(read(pipefd[0],&signal_byte,1)==1);
   close(pipefd[0]);
   OD_TEST_CHECK(waitpid(child,&status,0)==child && status==0);
   OD_TEST_CHECK(od_unlock_file(reader));
   OD_TEST_CHECK(pipe(pipefd)==0);
   child=fork();
   OD_TEST_CHECK(child>=0);
   if(!child)
   {
      int fd=open(path,O_RDWR);
      if(fd<0 || flock(fd,LOCK_EX|LOCK_NB)!=0) _exit(4);
      if(write(pipefd[1],"W",1)!=1) _exit(5);
      alarm(5);
      for(;;) pause();
   }
   close(pipefd[1]);
   OD_TEST_CHECK(read(pipefd[0],&signal_byte,1)==1);
   close(pipefd[0]);
   status=od_lock_file(path,TRUE,20,OD_LOCK_NATIVE,&reader,&reason);
   OD_TEST_CHECK(kill(child,SIGKILL)==0);
   OD_TEST_CHECK(status==OD_RESERVE_PENDING);
   OD_TEST_CHECK(waitpid(child,&status,0)==child && WIFSIGNALED(status));
   OD_TEST_CHECK(symlink(path,"alias.lock")==0);
   OD_TEST_CHECK(od_lock_file("alias.lock",TRUE,0,OD_LOCK_NATIVE,&reader,&reason)==OD_RESERVE_ERROR);
   OD_TEST_CHECK(reason.code!=0 && remove("alias.lock")==0);
   OD_TEST_CHECK(od_lock_file(path,FALSE,0,OD_LOCK_NATIVE,&writer,&reason)==OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_unlock_file(writer) && remove(path)==0);
#else
   const wchar_t *path = path_native;
   HANDLE file, ready;
   char program[MAX_PATH], name[64], command[128];
   STARTUPINFOA startup;
   PROCESS_INFORMATION process;
   ZeroMemory(&startup, sizeof(startup));
   startup.cb = sizeof(startup);
   sprintf(name, "ODLock-%lu", (unsigned long)GetCurrentProcessId());
   sprintf(command, "peer %s", name);
   ready = CreateEventA(NULL, TRUE, FALSE, name);
   OD_TEST_CHECK(ready && GetModuleFileNameA(NULL, program, sizeof(program)));
   OD_TEST_CHECK(od_lock_file(path,TRUE,0,OD_LOCK_NATIVE,&reader,&reason)==OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(CreateProcessA(program, command, NULL, NULL, FALSE, 0, NULL,
      NULL, &startup, &process));
   OD_TEST_CHECK(WaitForSingleObject(ready, 10000) == WAIT_OBJECT_0);
   OD_TEST_CHECK(od_unlock_file(reader));
   OD_TEST_CHECK(od_lock_file(path,FALSE,0,OD_LOCK_NATIVE,&writer,&reason)==OD_RESERVE_PENDING);
   OD_TEST_CHECK(TerminateProcess(process.hProcess, 1));
   OD_TEST_CHECK(WaitForSingleObject(process.hProcess, 5000) == WAIT_OBJECT_0);
   CloseHandle(process.hThread);
   CloseHandle(process.hProcess);
   CloseHandle(ready);
   file=CreateFileW(path,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
      NULL,OPEN_EXISTING,0,NULL);
   OD_TEST_CHECK(file!=INVALID_HANDLE_VALUE);
   OD_TEST_CHECK(LockFile(file,0,0,1,0));
   OD_TEST_CHECK(od_lock_file(path,TRUE,0,OD_LOCK_NATIVE,&reader,&reason)==OD_RESERVE_PENDING);
   OD_TEST_CHECK(CloseHandle(file));
   OD_TEST_CHECK(od_lock_file(path,FALSE,0,OD_LOCK_NATIVE,&writer,&reason)==OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_unlock_file(writer) && DeleteFileW(path));
#endif
   return 0;
}

int main(int argc, char **argv)
{
   const tODPathChar path[] = {'O','D','L','O','C','K','.','L','C','K',0};
   tODFileLock *first, *second, *writer;
#ifdef ODPLAT_WIN32
   if(argc == 2) return peer(argv[1]);
#else
   (void)argc;
   (void)argv;
#endif
   OD_TEST_CHECK(od_lock_file(path, TRUE, 0, OD_LOCK_PORTABLE, &first, NULL) == OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_lock_file(path, TRUE, 0, OD_LOCK_PORTABLE, &second, NULL) == OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_unlock_file(first));
   OD_TEST_CHECK(od_lock_file(path, FALSE, 15, OD_LOCK_PORTABLE, &writer, NULL) == OD_RESERVE_PENDING);
   OD_TEST_CHECK(writer == NULL);
   OD_TEST_CHECK(od_unlock_file(second));
   OD_TEST_CHECK(od_lock_file(path, FALSE, 0, OD_LOCK_PORTABLE, &writer, NULL) == OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_lock_file(path, TRUE, 0, OD_LOCK_PORTABLE, &first, NULL) == OD_RESERVE_PENDING);
   OD_TEST_CHECK(od_unlock_file(writer));
   OD_TEST_CHECK(native_lock()==0);
   OD_TEST_CHECK(od_get_exit_info() == NULL);
   OD_TEST_CHECK(remove("ODLOCK.LCK") == 0);
   return 0;
}
