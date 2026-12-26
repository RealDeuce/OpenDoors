#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#define UT_CUSTOM_MOCK_ODDetectGeometry
static BOOL available;
static BOOL utm_ODDetectGeometry(WORD *x, WORD *y)
{
   *x=80; *y=24; return available;
}
#endif
static void physical(void)
{
   WORD w=1,h=2;
   UT_ASSERT(!utt_od_physical_size(NULL,&h));
   UT_ASSERT(!utt_od_physical_size(&w,NULL));
   UT_ASSERT(!utt_od_physical_size(&w,&h));
   UT_ASSERT(!w && !h);
#if defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
   available=TRUE;
   UT_ASSERT(utt_od_physical_size(&w,&h));
   UT_ASSERT(w==80 && h==24);
#endif
}
static const UTTestCase ut_cases[]={{"independent console dimensions",physical}};
