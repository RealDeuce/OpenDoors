#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_InterlockedCompareExchange
#define UT_CUSTOM_MOCK__InterlockedCompareExchange
long utm_InterlockedCompareExchange(volatile long *p,long v,long c)
{ long prev=*p; if(prev==c) *p=v; return prev; }
long utm__InterlockedCompareExchange(volatile long *p,long v,long c)
{ return utm_InterlockedCompareExchange(p,v,c); }
#endif
static void outcome(void)
{
   const char *path=NULL;
   INT issue=-1, reason=-1;
   writebackPath="primary";
   writebackIssue=OD_WRITEBACK_STALE;
   writebackReason=ENOENT;
   writebackError=-1;
   UT_ASSERT_EQ_INT(-1,utt_od_get_writeback_info(&path,&issue,&reason));
   UT_ASSERT_NULL(path);
   UT_ASSERT_EQ_INT(-1,issue);
   writebackError=ERR_FILEOPEN;
   UT_ASSERT_EQ_INT(writebackError,utt_od_get_writeback_info(&path,&issue,&reason));
   UT_ASSERT_EQ_PTR(writebackPath,path);
   UT_ASSERT_EQ_INT(OD_WRITEBACK_STALE,issue);
   UT_ASSERT_EQ_INT(ENOENT,reason);
   writebackError=0;
   UT_ASSERT_EQ_INT(0,utt_od_get_writeback_info(NULL,NULL,NULL));
}
static const UTTestCase ut_cases[]={{"published result",outcome}};
