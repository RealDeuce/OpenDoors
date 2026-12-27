#define UT_CUSTOM_MOCK_fseek
#define UT_CUSTOM_MOCK_ftell
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_fread
#define UT_CUSTOM_MOCK_free
static BYTE test_data[8];
static int fail, seeks;
int utm_fseek(FILE *f,long n,int whence) { return fail == (whence == SEEK_SET ? 2 : 1) || (fail==7 && ++seeks==3); }
long utm_ftell(FILE *f) { return fail == 3 ? -1 : fail == 4 ? 65536L : 7; }
void *utm_malloc(size_t n) { return fail == 5 ? NULL : test_data; }
void utm_free(void *p) { UT_ASSERT_EQ_PTR(test_data,p); }
size_t utm_fread(void *p,size_t s,size_t n,FILE *f) { return fail == 6 ? 0 : n; }
static void read_image(void)
{
   tODHostImage image;
   for(fail=7;fail;--fail) UT_ASSERT(!utt_ODHostRead((FILE *)test_data,&image));
   UT_ASSERT(utt_ODHostRead((FILE *)test_data,&image));
   UT_ASSERT_EQ_UINT(7,image.size);
   UT_ASSERT_EQ_PTR(test_data,image.data);
}
static const UTTestCase ut_cases[] = {{"snapshot",read_image}};
