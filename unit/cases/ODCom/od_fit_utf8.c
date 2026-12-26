#define UT_CUSTOM_MOCK_ODDecodeUTF8
#define UT_CUSTOM_MOCK_od_unicode_to_cp437
#define UT_CUSTOM_MOCK_od_fit_text
int utm_ODDecodeUTF8(const BYTE *s, unsigned length, DWORD *ch)
{
   UT_ASSERT(length>=1 && length<=4);
   if(*s==0xff) return -1;
   if(*s==0xc3) return 0;
   *ch = *s;
   return 1;
}
int ODCALL utm_od_unicode_to_cp437(DWORD ch) {return ch=='X' ? -1 : (int)ch;}
size_t ODCALL utm_od_fit_text(char *data, size_t length, size_t cells)
{
   UT_ASSERT(data!=NULL);
   return length<cells ? length : cells;
}
static void fit(void)
{
   char s[]="Ae\314\201n\314\203C\314\247X\377\303";
   char omit[]="C\314\201Xyz";
   char bad[]="a\314";
   UT_ASSERT_EQ_UINT(0,utt_od_fit_utf8(NULL,0,3,0));
   UT_ASSERT_EQ_UINT(7,utt_od_fit_utf8(s,sizeof(s)-1,9,'?'));
   UT_ASSERT(!memcmp(s,"A\202\244\200???",7));
   UT_ASSERT_EQ_UINT(4,utt_od_fit_utf8(omit,sizeof(omit)-1,4,0));
   UT_ASSERT(!memcmp(omit,"C\314\201y",4));
   UT_ASSERT_EQ_UINT(2,utt_od_fit_utf8(bad,2,5,0));
}
static const UTTestCase ut_cases[]={{"counted UTF-8 composition and replacement",fit}};
