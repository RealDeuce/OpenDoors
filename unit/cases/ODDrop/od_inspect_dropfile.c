#define UT_CUSTOM_MOCK_od_inspect_dropfile_ex
static const tODCaller *out;
const char *ODCALL utm_od_inspect_dropfile_ex(const char *path, INT mode,
   const INT *formats, WORD count, const tODCaller **result, INT *category)
{
   UT_ASSERT(path && *path == 'x' && mode == OD_DROP_DETECT);
   UT_ASSERT(count == 1 && *formats == DORINFO1);
   UT_ASSERT_EQ_PTR(&out,result);
   UT_ASSERT_NULL(category);
   return path;
}
static void forward(void)
{
   const char *path = "x";
   UT_ASSERT_EQ_PTR(path,utt_od_inspect_dropfile(path,DORINFO1,&out));
}
static const UTTestCase ut_cases[] = {{"existing filter",forward}};
