#define UT_CUSTOM_MOCK_strlen
#define UT_CUSTOM_MOCK_strcpy
size_t utm_strlen(const char *s) { size_t n = 0; while(s[n]) ++n; return n; }
char *utm_strcpy(char *out, const char *s)
{
   char *start = out;
   while((*out++ = *s++) != 0) {}
   return start;
}
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_memmove
#define UT_CUSTOM_MOCK_free
static char buf[2][61];
static int index_next;
static unsigned releases;
void *utm_malloc(size_t n)
{
   UT_ASSERT_EQ_UINT(61, n);
   if(index_next == 2) return NULL;
   return buf[index_next++];
}
void utm_free(void *p) { if(p) ++releases; }
void *utm_memmove(void *dst, const void *src, size_t n)
{
   size_t i;
   for(i = 0; i < n; ++i) ((char *)dst)[i] = ((const char *)src)[i];
   return dst;
}
static void paths(void)
{
   char input[61];
   memset(input, 'a', 60);
   input[59] = 0;
   UT_ASSERT(utt_ODStoreDropPath(input, FALSE));
   UT_ASSERT(!strcmp(od_control.info_path, input));
   UT_ASSERT_NULL(pszDoorDropPath);
   input[59] = 'b';
   input[60] = 0;
   UT_ASSERT(utt_ODStoreDropPath(input, FALSE));
   UT_ASSERT(!*od_control.info_path);
   UT_ASSERT_EQ_PTR(buf[0], pszDoorDropPath);
   UT_ASSERT(utt_ODStoreDropPath(pszDoorDropPath, TRUE));
   UT_ASSERT_EQ_PTR(buf[1], odOverrides.path);
   input[0] = 'c';
   UT_ASSERT(!utt_ODStoreDropPath(input, FALSE));
   UT_ASSERT_EQ_INT(ERR_MEMORY, od_control.od_error);
   UT_ASSERT_EQ_UINT(0, releases);
   UT_ASSERT_EQ_INT('a', pszDoorDropPath[0]);
   UT_ASSERT(utt_ODStoreDropPath("short", FALSE));
   UT_ASSERT_EQ_UINT(1, releases);
   UT_ASSERT_NULL(pszDoorDropPath);
   UT_ASSERT_EQ_INT('b', odOverrides.path[59]);
}
static const UTTestCase ut_cases[] = {{"drop file path", paths}};
