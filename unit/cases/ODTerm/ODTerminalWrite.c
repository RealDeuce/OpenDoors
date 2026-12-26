#define UT_CUSTOM_MOCK_write
#define UT_CUSTOM_MOCK___error
#define UT_CUSTOM_MOCK___errno_location
static int code, calls;
int *utm___error(void){return &code;}
int *utm___errno_location(void){return &code;}
ssize_t utm_write(int fd,const void *data,size_t size)
{
   ++calls;
   if(calls==1) return -1;
   if(calls==2) return 0;
   UT_ASSERT(*(const char *)data=='a'+3-(int)size);
   return 1;
}
static void partial(void)
{
   code=EIO;
   UT_ASSERT(!utt_ODTerminalWrite(&editor,"abc",3));
   code=EINTR;
   calls=0;
   UT_ASSERT(!utt_ODTerminalWrite(&editor,"abc",3));
   UT_ASSERT(utt_ODTerminalWrite(&editor,"abc",3));
   UT_ASSERT_EQ_INT(5,calls);
}
static const UTTestCase ut_cases[]={{"short and interrupted writes",partial}};
