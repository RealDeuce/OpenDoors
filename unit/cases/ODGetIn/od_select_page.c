#define UT_CUSTOM_MOCK_od_read_prompt
#define UT_CUSTOM_MOCK_od_print_batch
#define UT_CUSTOM_MOCK_strlen
static char test_text[120], key;
static BOOL fail;
size_t utm_strlen(const char *s) {size_t n=0; while(s[n]) ++n; return n;}
BOOL ODCALL utm_od_print_batch(const tODLiteralRun *runs, INT n)
{
   INT i;
   *test_text=0;
   for(i=0;i<n;++i)
   {
      UT_ASSERT(runs[i].attribute == (i<3 ? 4 : 2));
      strncat(test_text,runs[i].data,runs[i].size);
   }
   return !fail;
}
INT ODCALL utm_od_read_prompt(char *out, WORD n, const char *allowed, const tODReadOptions *o)
{
   UT_ASSERT(n==2 && o->cancel==27 && !o->mask && o->flags==OD_READ_DEADLINE);
   if(!key) return OD_READ_TIMEOUT;
   UT_ASSERT(strchr(allowed,key)!=NULL);
   *out=key;
   return OD_READ_OK;
}
static void select_large_page(void)
{
   static tODChoicePage p={65536UL,65538UL,1,4,2,"< ","> ","X"};
   tODReadOptions o;
   const char *items[2];
   DWORD index=0;
   items[0]="A";
   memset(&o,0,sizeof(o));
   o.flags=OD_READ_DEADLINE|OD_READ_ECHO;
   key='N';
   UT_ASSERT_EQ_INT(OD_READ_PAGE,utt_od_select_page(&index,items,1,&p,&o));
   UT_ASSERT(index==65537UL && !strcmp(test_text,"1. A\r\n< > X\r\n"));
   p.first=index; key='1';
   UT_ASSERT_EQ_INT(OD_READ_OK,utt_od_select_page(&index,items,1,&p,&o));
   UT_ASSERT(index==65537UL && !strcmp(test_text,"1. A\r\n< X\r\n"));
   p.previous=NULL; p.next=NULL; p.quit=NULL;
   key='P';
   UT_ASSERT_EQ_INT(OD_READ_PAGE,utt_od_select_page(&index,items,1,&p,&o));
   UT_ASSERT(index==65536UL && !strcmp(test_text,"1. A\r\n[P]rev [Q]uit\r\n"));
   p.first=0; key='Q';
   UT_ASSERT_EQ_INT(OD_READ_CANCELLED,utt_od_select_page(&index,items,1,&p,&o));
   UT_ASSERT(index==65536UL && !strcmp(test_text,"1. A\r\n[N]ext [Q]uit\r\n"));
   p.size=2; p.total=1;
   key=0;
   UT_ASSERT_EQ_INT(OD_READ_TIMEOUT,utt_od_select_page(&index,items,1,&p,&o));
   p.total=65538UL; p.size=1;
   fail=TRUE;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,&p,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(NULL,items,1,&p,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,NULL,1,&p,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,NULL,&o));
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,&p,NULL));
   p.size=0;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,&p,&o));
   p.size=10;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,&p,&o));
   p.size=2; p.first=p.total;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,&p,&o));
   p.first=1;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,&p,&o));
   p.first=0;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,1,&p,&o));
   items[1]=NULL;
   UT_ASSERT_EQ_INT(OD_READ_ERROR,utt_od_select_page(&index,items,2,&p,&o));
   UT_ASSERT_EQ_INT(ERR_PARAMETER,od_control.od_error);
}
static const UTTestCase ut_cases[]={{"paged selection beyond 64K",select_large_page}};
