#include <string.h>
#include <stdlib.h>
#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_strncasecmp
#define utm_strnicmp utm_strncasecmp
#endif
#define UT_CUSTOM_MOCK_strnicmp
int utm_strnicmp(const char *a,const char *b,size_t n) { while(n && *a && (*a|32)==(*b|32)) {++a;++b;--n;} return n ? *a-*b : 0; }
#include "drop_strings.h"
#define UT_CUSTOM_MOCK_strncmp
int utm_strncmp(const char *a,const char *b,size_t n) { while(n && *a && *a==*b) { ++a; ++b; --n; } return n ? *a-*b : 0; }
static void ports(void)
{
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("COMA",TRUE));
   UT_ASSERT_EQ_INT(1,utt_ODLegacyPort("01 ",FALSE));
   UT_ASSERT_EQ_INT(1,utt_ODLegacyPort(" +01  ",FALSE));
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("01 2",FALSE));
   UT_ASSERT_EQ_INT(10,utt_ODLegacyPort("com10:", TRUE));
   UT_ASSERT_EQ_INT(0,utt_ODLegacyPort("COM0:STDIO", TRUE));
   UT_ASSERT_EQ_INT(1,utt_ODLegacyPort("COM1", TRUE));
   UT_ASSERT_EQ_INT(2,utt_ODLegacyPort(" +002", FALSE));
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("3", TRUE));
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("+", FALSE));
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("COM1:x", TRUE));
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("COM0:BOGUS", TRUE));
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("38400", FALSE));
   UT_ASSERT_EQ_INT(-1,utt_ODLegacyPort("0x", FALSE));
   UT_ASSERT_EQ_INT(0,utt_ODLegacyPort("COM0:SOCKET8", TRUE));
   UT_ASSERT_EQ_INT(0,utt_ODLegacyPort("COM0:HANDLE7", TRUE));
}
static const UTTestCase ut_cases[] = {{"ports", ports}};
