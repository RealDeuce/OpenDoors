#include <string.h>
#include <stdlib.h>
#define UT_CUSTOM_MOCK_ODLegacyNumber
BOOL utm_ODLegacyNumber(const char *s, WORD *value)
{
   *value = 0;
   if(!*s) return FALSE;
   while(*s)
   {
      if(*s < '0' || *s > '9') return FALSE;
      *value = (WORD)(*value * 10U + (*s++ - '0'));
   }
   return TRUE;
}
#define UT_CUSTOM_MOCK_ODLegacyPort
INT utm_ODLegacyPort(const char *s, BOOL com)
{
   if(com) {
      if(s[0]!='C'||s[1]!='O'||s[2]!='M') return -1;
      s+=3;
   }
   if(*s==' ') ++s;
   if(*s=='+') ++s;
   if(*s<'0'||*s>'9'||s[1]=='x') return -1;
   while(*s=='0' && s[1]) ++s; return *s-'0';
}
#ifdef ODPLAT_NIX
#define UT_CUSTOM_MOCK_strncasecmp
#define utm_strnicmp utm_strncasecmp
#endif
#define UT_CUSTOM_MOCK_strnicmp
int utm_strnicmp(const char *a,const char *b,size_t n) { while(n && *a && (*a|32)==(*b|32)) {++a;++b;--n;} return n ? *a-*b : 0; }
#include "drop_strings.h"
#define UT_CUSTOM_MOCK_ODParseOpenHandle
#define UT_CUSTOM_MOCK_ODLaunchNode
#define UT_CUSTOM_MOCK_strncmp
static tODLaunch launch;
static tODTextRecord r;
static int node;
#define UT_CUSTOM_MOCK_ODLaunchType
static INT utm_ODLaunchType(const char *s) { return node < 0 ? NO_DOOR_FILE : DORINFO1; }
INT utm_ODLaunchNode(const char *s) { return node; }
BOOL utm_ODParseOpenHandle(const char *s, DWORD_PTR *n)
{
   if(*s == '+') ++s;
   if(!*s) return FALSE;
   *n = 0;
   while(*s)
   {
      if(*s < '0' || *s > '9') return FALSE;
      *n = *n * 10 + (*s++ - '0');
   }
   return TRUE;
}
int utm_strncmp(const char *a, const char *b, size_t n)
{
   while(n && *a && *a == *b) { ++a; ++b; --n; }
   return n ? (BYTE)*a - (BYTE)*b : 0;
}
static BOOL describe(INT type, unsigned count)
{
   launch.info.format = type;
   launch.storage = &r;
   r.count = count;
   return utt_ODDescribeLegacy(&launch);
}
static void layouts(void)
{
   unsigned i;
   for(i = 0; i < 64; ++i) utm_strcpy(r.line[i],"1");
   UT_ASSERT(!describe(DORINFO1, 11));
   utm_strcpy(r.line[3], "COM0");
   utm_strcpy(r.line[6], "Real");
   utm_strcpy(r.line[7], "Deuce");
   node = 10;
   UT_ASSERT(describe(DORINFO1, 12));
   UT_ASSERT(utm_strcmp("Real Deuce",launch.info.name)==0);
   UT_ASSERT(utm_strcmp("10",launch.info.node)==0);
   r.line[7][0] = 0;
   node = 9;
   UT_ASSERT(describe(DORINFO1, 12));
   UT_ASSERT(utm_strcmp("9",launch.info.node)==0);
   UT_ASSERT(utm_strcmp("Real",launch.info.name)==0);
   node = -1;
   UT_ASSERT(describe(DORINFO1,12));
   UT_ASSERT(utm_strcmp("",launch.info.node)==0);
   r.line[0][0] = 0;
   UT_ASSERT(!describe(DORINFO1, 12));
   utm_strcpy(r.line[0],"17");
   utm_strcpy(r.line[3],"1");
   utm_strcpy(r.line[7],"1");
   UT_ASSERT(describe(CHAINTXT,30));
   UT_ASSERT_EQ_PTR(r.line[1],launch.info.alias);
   r.line[2][0] = 0;
   UT_ASSERT(describe(CHAINTXT,30));
   r.line[1][0]=0;
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[2],"1");
   utm_strcpy(r.line[1],"1");
   utm_strcpy(r.line[19],"KB");
   UT_ASSERT(describe(CHAINTXT,30));
   UT_ASSERT(!utm_strcmp(launch.info.connection,"local"));
   utm_strcpy(r.line[19],"9600");
   utm_strcpy(r.line[15],"1.");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15],"1.a");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15],"1.0");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15],"1.0a");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "\t +309.75");
   UT_ASSERT(describe(CHAINTXT,30));
   UT_ASSERT(!utm_strcmp(r.line[15],"\t +309.75"));
   utm_strcpy(r.line[15], "    2760.00");
   UT_ASSERT(describe(CHAINTXT,30));
   UT_ASSERT(!utm_strcmp(r.line[15],"    2760.00"));
   utm_strcpy(r.line[15], "    -180.00");
   UT_ASSERT(describe(CHAINTXT,30));
   UT_ASSERT(!utm_strcmp(r.line[15],"    -180.00"));
   utm_strcpy(r.line[15], "1966080.00");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "-1966080.00");
   UT_ASSERT(describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "-1966140.00");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "-60");
   UT_ASSERT(describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "--60");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "-+1");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "-.00");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "3600.00");
   UT_ASSERT(describe(CHAINTXT,30));
   utm_strcpy(r.line[15], " 120");
   UT_ASSERT(describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "  .00");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "120.00x");
   UT_ASSERT(!describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "120.50");
   UT_ASSERT(describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "  -60.00");
   UT_ASSERT(describe(CHAINTXT,30));
   utm_strcpy(r.line[15], "1");
   UT_ASSERT(!describe(TRIBBSSYS,20)); /* Real is not a minute balance. */
   utm_strcpy(r.line[6], "1");
   utm_strcpy(r.line[11]," +01");
   UT_ASSERT(describe(TRIBBSSYS,19));
   UT_ASSERT(!utm_strcmp("serial",launch.info.connection));
   UT_ASSERT(describe(TRIBBSSYS,20));
   UT_ASSERT_EQ_PTR(r.line[18],launch.info.alias);
   UT_ASSERT(describe(SFDOORSDAT,32));
   UT_ASSERT_EQ_PTR(r.line[23],launch.info.node);
   utm_strcpy(r.line[11], "01");
   UT_ASSERT(describe(TRIBBSSYS,20));
   UT_ASSERT(!utm_strcmp("serial",launch.info.connection));
   UT_ASSERT(!utm_strcmp("01",launch.info.endpoint));
   utm_strcpy(r.line[11], "00");
   UT_ASSERT(describe(TRIBBSSYS,20));
   UT_ASSERT(!utm_strcmp("local",launch.info.connection));
   utm_strcpy(r.line[20], "001");
   UT_ASSERT(describe(CHAINTXT,30));
   UT_ASSERT(!utm_strcmp("serial",launch.info.connection));
   utm_strcpy(r.line[5], "02");
   UT_ASSERT(describe(SFDOORSDAT,32));
   UT_ASSERT(!utm_strcmp("serial",launch.info.connection));
   utm_strcpy(r.line[5], "0x");
   UT_ASSERT(!describe(SFDOORSDAT,32));
   utm_strcpy(r.line[5], "0");
   UT_ASSERT(describe(SFDOORSDAT,32));
   UT_ASSERT(!utm_strcmp("local",launch.info.connection));
   utm_strcpy(r.line[28],"COM1");
   UT_ASSERT(describe(CALLINFO,31));
   UT_ASSERT_EQ_PTR(r.line[0],launch.info.name);
   utm_strcpy(r.line[28],"10");
   utm_strcpy(r.line[27],"LOCAL");
   utm_strcpy(r.line[7],"absent");
   UT_ASSERT(describe(CALLINFO,31));
   UT_ASSERT(!utm_strcmp(launch.info.connection,"local"));
   utm_strcpy(r.line[28],"bad");
   UT_ASSERT(!describe(CALLINFO,31));
   UT_ASSERT(!describe(DOORSYS_GAP,5));
   utm_strcpy(r.line[4],"M");
   UT_ASSERT(describe(DOORSYS_GAP,5));
   utm_strcpy(r.line[4],"G");
   UT_ASSERT(describe(DOORSYS_GAP,5));
   UT_ASSERT_EQ_INT(DOORSYS_DRWY,launch.info.format);
   utm_strcpy(r.line[1],"-1");
   UT_ASSERT(describe(DOORSYS_GAP,5));
   UT_ASSERT(utm_strcmp("local",launch.info.connection)==0);
   utm_strcpy(r.line[1],"-10");
   UT_ASSERT(!describe(DOORSYS_GAP,5));
   utm_strcpy(r.line[1],"0");
   utm_strcpy(r.line[0],"COMER");
   UT_ASSERT(describe(DOORSYS_GAP,5));
   utm_strcpy(r.line[1],"A");
   UT_ASSERT(!describe(DOORSYS_GAP,5));
   utm_strcpy(r.line[1],"");
   UT_ASSERT(!describe(DOORSYS_GAP,5));
   utm_strcpy(r.line[1],"1");
   utm_strcpy(r.line[0],"COM0:STDIO");
   utm_strcpy(r.line[14],"65536");
   UT_ASSERT(!describe(DOORSYS_GAP,31));
   utm_strcpy(r.line[14]," 42");
   utm_strcpy(r.line[18]," 30");
   UT_ASSERT(describe(DOORSYS_GAP,31));
   utm_strcpy(r.line[18],"32768");
   UT_ASSERT(!describe(DOORSYS_GAP,31));
   utm_strcpy(r.line[18],"30");
   utm_strcpy(r.line[14],"invalid");
   UT_ASSERT(!describe(DOORSYS_GAP,31));
   utm_strcpy(r.line[14],"1");
   UT_ASSERT(describe(DOORSYS_GAP,31));
   UT_ASSERT(utm_strcmp("stdio",launch.info.connection)==0);
   utm_strcpy(r.line[0],"COM0:SOCKET45");
   UT_ASSERT(describe(DOORSYS_GAP,55));
   UT_ASSERT(utm_strcmp("45",launch.info.endpoint)==0);
   UT_ASSERT_EQ_INT(DOORSYS_WILDCAT,launch.info.format);
   UT_ASSERT_EQ_PTR(r.line[35],launch.info.alias);
   utm_strcpy(r.line[0],"COM0:HANDLE7");
   UT_ASSERT(describe(DOORSYS_GAP,31));
   utm_strcpy(r.line[0],"COM0:HANDLE?");
   UT_ASSERT(!describe(DOORSYS_GAP,31));
   utm_strcpy(r.line[0],"COM1");
   UT_ASSERT(describe(DOORSYS_GAP,52));
   UT_ASSERT_EQ_INT(DOORSYS_WILDCAT,launch.info.format);
   utm_strcpy(r.line[0],"COM1:");
   utm_strcpy(r.line[23],"a,b");
   UT_ASSERT(!describe(DOORSYS_GAP,31));
   UT_ASSERT(describe(DOORSYS_GAP,32));
   UT_ASSERT_EQ_PTR(r.line[26],launch.info.number);
   utm_strcpy(r.line[3],"65536");
   UT_ASSERT(!describe(DOORSYS_GAP,32));
   r.line[3][0] = 0;
   UT_ASSERT(!describe(DOORSYS_GAP,32));
   utm_strcpy(r.line[3],"1");
   r.line[9][0] = 0;
   UT_ASSERT(!describe(DOORSYS_GAP,32));
   utm_strcpy(r.line[9],"1");
   utm_strcpy(r.line[26],"bad");
   UT_ASSERT(!describe(DOORSYS_GAP,32));
   UT_ASSERT(!describe(DOORSYS_GAP,0));
   UT_ASSERT(!describe(CUSTOM, 5));
}
static const UTTestCase ut_cases[] = {{"primary formats", layouts}};
