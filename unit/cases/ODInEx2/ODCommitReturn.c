#include "../ODLog/errno_mock.h"
#define UT_CUSTOM_MOCK_ODHostSame
#define UT_CUSTOM_MOCK_ODMergeReturn
#define UT_CUSTOM_MOCK_fclose
#define UT_CUSTOM_MOCK_fopen
#define UT_CUSTOM_MOCK_fseek
#define UT_CUSTOM_MOCK_remove
#define UT_CUSTOM_MOCK_rename
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_strlen
#define UT_CUSTOM_MOCK_sprintf
static tODHostImage other;
static int fail, replaced, seeks;
#ifdef ODPLAT_NIX
#include <sys/stat.h>
#define UT_CUSTOM_MOCK_lstat
#define UT_CUSTOM_MOCK_fchmod
#define UT_CUSTOM_MOCK_fileno
static int saved_mode;
int utm_lstat(const char *p,struct stat *s)
{
   s->st_mode = (fail==12 ? 0120000 : 0100000) | 0600;
   return fail==13;
}
int utm_fileno(FILE *f) { return 5; }
int utm_fchmod(int fd,mode_t mode) { saved_mode=mode; return fail==14; }
#endif
static char temp[40], backup[40];
#ifdef ODPLAT_WIN32
#include <fcntl.h>
#include <sys/stat.h>
#define UT_CUSTOM_MOCK__open
#define UT_CUSTOM_MOCK__fdopen
#define UT_CUSTOM_MOCK__close
static int closed;
int utm__open(const char *name,int flags,...)
{
   UT_ASSERT_EQ_INT(_O_WRONLY|_O_BINARY|_O_CREAT|_O_EXCL,flags);
   if(fail==5) { errno=EEXIST; return -1; }
   return 42;
}
FILE *utm__fdopen(int fd,const char *mode)
{
   UT_ASSERT_EQ_INT(42,fd);
   UT_ASSERT(!strcmp(mode,"wb"));
   if(fail==19) { errno=ENOMEM; return NULL; }
   return (FILE *)temp;
}
int utm__close(int fd) { closed=fd; return 0; }
#define UT_CUSTOM_MOCK_MoveFileExA
BOOL WINAPI utm_MoveFileExA(LPCSTR a,LPCSTR b,DWORD mode) { ++replaced;return fail!=7; }
#endif
#define UT_CUSTOM_MOCK_strcpy
#define UT_CUSTOM_MOCK_ODFileAccessMode
BOOL utm_ODFileAccessMode(const char *p,int mode)
{
   return p==backup ? fail!=15 : fail!=16;
}
char *utm_strcpy(char *d,const char *s)
{
   char *p=d;
   while((*p++=*s++)!=0) {}
   return d;
}
BOOL utm_ODHostSame(const char *p,const tODHostImage *i) { errno=fail==1?ENOENT:0;return fail!=1 && !(fail==10 && i==&other); }
INT utm_ODMergeReturn(const tODHostImage *h,FILE *a,FILE *b,FILE *out,BOOL bin)
{ return fail==2 ? -1 : fail==3 ? 0 : 1; }
int utm_fclose(FILE *f) { return fail==4; }
FILE *utm_fopen(const char *p,const char *m) { return fail==5 ? NULL : (FILE *)temp; }
int utm_fseek(FILE *f,long n,int w) { return fail==6 || (fail==9 && ++seeks==2); }
int utm_remove(const char *p) { errno=24; return 0; }
int utm_rename(const char *a,const char *b) { if(a==temp) { ++replaced; return fail==7; }
   return fail==17; }
void *utm_malloc(size_t n) {if(n<=8) return fail==18 ? NULL : backup;
   return fail==8 ? NULL : temp;}
void utm_free(void *p) {}
size_t utm_strlen(const char *p) {size_t n=0; while(p[n]) ++n; return n;}
int utm_sprintf(char *d,const char *fmt,...)
{
   va_list args;
   va_start(args,fmt);
   utm_strcpy(d,va_arg(args,const char *));
   va_end(args);
   return 0;
}
static void commit(void)
{
   FILE *f=(FILE *)temp;
   szDropFilePath="primary";
   for(fail=0;fail<=11;++fail)
   {
      replaced=0;
      UT_ASSERT_EQ_INT(!fail||fail==3||fail==11,utt_ODCommitReturn("a.bbs",fail>=10 ? &other : &odPrimary,f,f,FALSE));
      if(fail==1) {
         UT_ASSERT_EQ_PTR(szDropFilePath,writebackPath);
         UT_ASSERT_EQ_INT(ENOENT,errno);
      }
      if(fail==10) {
         UT_ASSERT(!strcmp(writebackPath,"a.bbs"));
         UT_ASSERT_EQ_INT(0,errno);
      }
      UT_ASSERT_EQ_INT(!fail||fail==7||fail==11,replaced);
   }
#if defined(ODPLAT_WIN32)
   fail=5;
   UT_ASSERT(!utt_ODCommitReturn("a.bbs",&odPrimary,f,f,FALSE));
   UT_ASSERT_EQ_INT(EEXIST,errno);
   fail=19;
   UT_ASSERT(!utt_ODCommitReturn("a.bbs",&odPrimary,f,f,FALSE));
   UT_ASSERT_EQ_INT(42,closed);
   UT_ASSERT_EQ_INT(ENOMEM,errno);
#elif defined(ODPLAT_DOS) || defined(ODPLAT_DOS32)
   for(fail=15;fail<=18;++fail)
      UT_ASSERT(!utt_ODCommitReturn("a.bbs",&odPrimary,f,f,FALSE));
   fail=0;
   UT_ASSERT(!utt_ODCommitReturn("a",&odPrimary,f,f,FALSE));
   UT_ASSERT(!utt_ODCommitReturn("c/a",&odPrimary,f,f,FALSE));
   UT_ASSERT(!utt_ODCommitReturn("c\\a",&odPrimary,f,f,FALSE));
#elif defined(ODPLAT_NIX)
   UT_ASSERT_EQ_INT(0600,saved_mode);
   for(fail=12;fail<=14;++fail)
      UT_ASSERT(!utt_ODCommitReturn("file",&odPrimary,f,f,FALSE));
#endif
}
static const UTTestCase ut_cases[]={{"verify before replacement",commit}};
