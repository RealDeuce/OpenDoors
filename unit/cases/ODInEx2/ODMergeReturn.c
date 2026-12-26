#define UT_CUSTOM_MOCK_fwrite
#define UT_CUSTOM_MOCK_fgetc
#define UT_CUSTOM_MOCK_ferror
#define UT_CUSTOM_MOCK_fgets
#define UT_CUSTOM_MOCK_strlen
#define UT_CUSTOM_MOCK_strcmp
static char *first,*last;
static int fail;
static char result[256];
static unsigned used;
size_t utm_strlen(const char *s) { size_t i=0; while(s[i]) ++i; return i; }
int utm_strcmp(const char *p,const char *q) { while(*p && *p==*q) { ++p;++q; } return *p-*q; }
size_t utm_fwrite(const void *p,size_t size,size_t n,FILE *out)
{
   if(fail==1) return 0;
   memcpy(result+used,p,n);
   used+=(unsigned)n;
   result[used]=0;
   return n;
}
int utm_ferror(FILE *f) { return fail==2 || (fail==3 && f==(FILE *)&last); }
int utm_fgetc(FILE *f)
{
   char **p=(char **)f;
   return **p ? *(*p)++ : EOF;
}
char *utm_fgets(char *p,int n,FILE *f)
{
   char *q=p;
   int c;
   while(--n && (c=utm_fgetc(f))!=EOF) { *q++=(char)c; if(c=='\n') break; }
   *q=0;
   return p==q ? NULL:p;
}
static int merge(char *raw,char *a,char *b,BOOL binary)
{
   tODHostImage image;
   first=a;last=b;used=0;
   image.data=(BYTE *)raw;
   image.size=utm_strlen(raw);
   return utt_ODMergeReturn(&image,(FILE *)&first,(FILE *)&last,(FILE *)result,binary);
}
static void patch(void)
{
   UT_ASSERT_EQ_INT(1,merge("01\r\nold\nextra","1\nOLD\n","1\nnew\n",FALSE));
   UT_ASSERT(!utm_strcmp(result,"01\r\nnew\nextra"));
   UT_ASSERT_EQ_INT(0,merge("01","1\n","1\n",FALSE));
   UT_ASSERT_EQ_INT(1,merge("Axy","123","143",TRUE));
   UT_ASSERT(!utm_strcmp(result,"A4y"));
   UT_ASSERT_EQ_INT(0,merge("Axy","1","1",TRUE));
   UT_ASSERT_EQ_INT(-1,merge("a","a","",TRUE));
   UT_ASSERT_EQ_INT(-1,merge("a","","b",TRUE));
   UT_ASSERT_EQ_INT(-1,merge("a","a\n","",FALSE));
   UT_ASSERT_EQ_INT(-1,merge("a","","a\n",FALSE));
   UT_ASSERT_EQ_INT(-1,merge("a","a\n","b",FALSE));
   UT_ASSERT_EQ_INT(1,merge("\na\032","\na\n","\nb\r\n",FALSE));
   UT_ASSERT_EQ_INT(1,merge("a","a\n","\n",FALSE));
   UT_ASSERT_EQ_INT(0,merge("a","","",FALSE));
   UT_ASSERT_EQ_INT(1,merge("a","a\n","b\n",FALSE));
   UT_ASSERT_EQ_INT(1,merge("\032opaque\n1","a\n1\n","a\n2\n",FALSE));
   UT_ASSERT(!utm_strcmp(result,"\032opaque\n2"));
   fail=3;
   UT_ASSERT_EQ_INT(-1,merge("a","a\n","a\n",FALSE));
   fail=1;
   UT_ASSERT_EQ_INT(-1,merge("1","1","2",TRUE));
   UT_ASSERT_EQ_INT(-1,merge("1","1\n","2\n",FALSE));
   fail=2;
   UT_ASSERT_EQ_INT(-1,merge("a","","",FALSE));
}
static const UTTestCase ut_cases[] = {{"patch",patch}};
