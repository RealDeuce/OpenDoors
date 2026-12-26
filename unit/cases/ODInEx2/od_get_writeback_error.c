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
   UT_ASSERT_EQ_INT(-1,utt_od_get_writeback_error());
   writebackError = ERR_FILEOPEN;
   UT_ASSERT_EQ_INT(ERR_FILEOPEN,utt_od_get_writeback_error());
   writebackError = ERR_NONE;
   UT_ASSERT_EQ_INT(ERR_NONE,utt_od_get_writeback_error());
}
static const UTTestCase ut_cases[]={{"independent return status",outcome}};
