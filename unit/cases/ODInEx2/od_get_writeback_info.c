#define UT_CUSTOM_MOCK_od_get_writeback_error
static INT code;
INT ODCALL utm_od_get_writeback_error(void) { return code; }
static void outcome(void)
{
   const char *path=NULL;
   INT issue=-1, reason=-1;
   writebackPath="primary";
   writebackIssue=OD_WRITEBACK_STALE;
   writebackReason=ENOENT;
   code=-1;
   UT_ASSERT_EQ_INT(-1,utt_od_get_writeback_info(&path,&issue,&reason));
   UT_ASSERT_NULL(path);
   UT_ASSERT_EQ_INT(-1,issue);
   code=ERR_FILEOPEN;
   UT_ASSERT_EQ_INT(code,utt_od_get_writeback_info(&path,&issue,&reason));
   UT_ASSERT_EQ_PTR(writebackPath,path);
   UT_ASSERT_EQ_INT(OD_WRITEBACK_STALE,issue);
   UT_ASSERT_EQ_INT(ENOENT,reason);
   code=0;
   UT_ASSERT_EQ_INT(0,utt_od_get_writeback_info(NULL,NULL,NULL));
}
static const UTTestCase ut_cases[]={{"published result",outcome}};
