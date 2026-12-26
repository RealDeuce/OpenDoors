#include "drop_strings.h"
#define UT_CUSTOM_MOCK_atoi
int utm_atoi(const char *s) { UT_ASSERT_EQ_INT(0,utm_strcmp(s,"01")); return 1; }
#define UT_CUSTOM_MOCK_stricmp
#define UT_CUSTOM_MOCK_strcasecmp
#ifdef ODPLAT_NIX
int utm_strcasecmp(const char *a,const char *b)
#else
int utm_stricmp(const char *a,const char *b)
#endif
{ return utm_strcmp(a,b); }
static tODLaunch launch;
static tODDropSource source;
static tODTextRecord text;
static tDoorDrop ini;
static void read_source(INT format)
{
   launch.info.format = format;
   UT_ASSERT(utt_od_get_dropfile_source(&launch.info,&source));
}
static void launcher(void)
{
   unsigned i;
   UT_ASSERT(!utt_od_get_dropfile_source(NULL,&source));
   UT_ASSERT(!utt_od_get_dropfile_source(&launch.info,NULL));
   launch.info.format = CUSTOM;
   UT_ASSERT(!utt_od_get_dropfile_source(&launch.info,&source));
   for(i=0;i<19;++i) launch.bbs.line[i] = "";
   launch.bbs.line[7] = "Y";
   launch.bbs.line[8] = "N";
   launch.bbs.line[18] = "Y";
   read_source(BBSDEVDRP);
   UT_ASSERT_EQ_INT(1,source.local_display);
   UT_ASSERT_EQ_INT(1,source.ansi);
   UT_ASSERT_EQ_INT(0,source.rip);
   UT_ASSERT_EQ_PTR(launch.bbs.line[10],source.deadline);
   UT_ASSERT_EQ_PTR(launch.bbs.line[14],source.bbs_name);
   UT_ASSERT_NULL(source.location);
   launch.bbs.line[18] = "N";
   read_source(BBSDEVDRP);
   UT_ASSERT_EQ_INT(0,source.local_display);
   launch.storage = &ini;
   read_source(DOORDROPINI);
   UT_ASSERT(!source.rows && !source.location && source.local_display == -1);
   for(i=0;i<KeyCount;++i) ini.seen[i]=TRUE;
   utm_strcpy(ini.value[Terminal],"ansi");
   utm_strcpy(ini.value[Rip],"1");
   read_source(DOORDROPINI);
   UT_ASSERT_EQ_INT(1,source.ansi);
   UT_ASSERT_EQ_INT(1,source.rip);
   UT_ASSERT_EQ_PTR(ini.value[Location],source.location);
   UT_ASSERT_EQ_PTR(ini.value[TimeLeft],source.seconds);
   UT_ASSERT_EQ_INT(0,source.local_display);
   utm_strcpy(ini.value[Terminal],"avatar");
   read_source(DOORDROPINI);
   UT_ASSERT_EQ_INT(1,source.avatar);
   UT_ASSERT_EQ_INT(1,source.ansi);
   UT_ASSERT_EQ_INT(0,source.rip);
   utm_strcpy(ini.value[Terminal],"plain");
   read_source(DOORDROPINI);
   UT_ASSERT_EQ_INT(0,source.ansi);
   ini.value[Rip][0]=0;
   utm_strcpy(ini.value[Terminal],"ansi");
   read_source(DOORDROPINI);
   UT_ASSERT_EQ_INT(0,source.rip);
}
static void legacy(void)
{
   launch.storage = &text;
   utm_strcpy(text.line[2],"0");
   text.value[9]=2;
   read_source(DOOR32SYS);
   UT_ASSERT_EQ_PTR(text.line[2],source.baud);
   UT_ASSERT(source.ansi && source.avatar && !source.rip);
   UT_ASSERT(!source.columns && source.local_display == -1);
   read_source(DORINFO1);
   UT_ASSERT_EQ_PTR(text.line[0],source.bbs_name);
   UT_ASSERT_EQ_PTR(text.line[8],source.location);
   UT_ASSERT_EQ_PTR(text.line[11],source.minutes);
   utm_strcpy(text.line[13],"01");
   read_source(CHAINTXT);
   UT_ASSERT_EQ_INT(1,source.ansi);
   UT_ASSERT_EQ_PTR(text.line[15],source.seconds);
   UT_ASSERT_EQ_PTR(text.line[8],source.columns);
   utm_strcpy(text.line[9],"T");
   read_source(SFDOORSDAT);
   UT_ASSERT_EQ_INT(1,source.ansi);
   UT_ASSERT_EQ_INT(-1,source.rip);
   text.count = 34;
   utm_strcpy(text.line[9],"true");
   utm_strcpy(text.line[33],"true");
   read_source(SFDOORSDAT);
   UT_ASSERT_EQ_INT(1,source.rip);
   UT_ASSERT_EQ_INT(1,source.ansi);
   utm_strcpy(text.line[9],"F");
   utm_strcpy(text.line[33],"T");
   read_source(SFDOORSDAT);
   UT_ASSERT_EQ_INT(1,source.rip);
   utm_strcpy(text.line[33],"F");
   read_source(SFDOORSDAT);
   UT_ASSERT_EQ_INT(0,source.rip);
   read_source(CALLINFO);
   UT_ASSERT_EQ_PTR(text.line[22],source.rows);
   read_source(TRIBBSSYS);
   UT_ASSERT_EQ_PTR(text.line[13],source.locked_baud);
   read_source(DOORSYS_DRWY);
   UT_ASSERT_EQ_PTR(text.line[1],source.port);
   utm_strcpy(text.line[19],"RIP");
   read_source(DOORSYS_GAP);
   UT_ASSERT_EQ_INT(1,source.rip);
   UT_ASSERT_EQ_INT(1,source.ansi);
   utm_strcpy(text.line[19],"GR");
   read_source(DOORSYS_WILDCAT);
   UT_ASSERT_EQ_INT(1,source.ansi);
   UT_ASSERT_EQ_INT(0,source.rip);
   utm_strcpy(text.line[19],"gr");
   read_source(DOORSYS_GAP);
   UT_ASSERT_EQ_INT(1,source.ansi);
   utm_strcpy(text.line[19],"NG");
   read_source(DOORSYS_GAP);
   UT_ASSERT_EQ_INT(0,source.ansi);
}
static const UTTestCase ut_cases[]={{"launcher values",launcher},{"legacy values",legacy}};
