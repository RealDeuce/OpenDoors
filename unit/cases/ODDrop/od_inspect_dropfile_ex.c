#define UT_CUSTOM_MOCK_od_inspect_dropfile_detailed
const char *ODCALL utm_od_inspect_dropfile_detailed(const char *path, INT mode,
   const INT *formats, WORD count, const tODCaller **result, INT *category,
   char *failed, size_t capacity, INT *reason)
{
   UT_ASSERT(!failed && !capacity && !reason);
   UT_ASSERT(mode==OD_DROP_SEARCH && count==1 && *formats == DOOR32SYS);
   UT_ASSERT(result && category);
   return path;
}
static void forward(void)
{
   INT kind, format=DOOR32SYS;
   const tODCaller *record;
   const char *path="dir";
   UT_ASSERT_EQ_PTR(path,utt_od_inspect_dropfile_ex(path,OD_DROP_SEARCH,&format,1,&record,&kind));
}
static const UTTestCase ut_cases[] = {{"forward",forward}};
