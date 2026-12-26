#define UT_CUSTOM_MOCK_od_read_integer_styled
INT ODCALL utm_od_read_integer_styled(INT32 *v,INT32 l,INT32 h,const char *msg,
   const tODReadOptions *o,INT attr)
{
   UT_ASSERT(v && l==1 && h==10 && !msg && !o && attr==-1);
   return OD_READ_INVALID;
}
static void legacy(void)
{
   INT32 value;
   UT_ASSERT_EQ_INT(OD_READ_INVALID,utt_od_read_integer(&value,1,10,NULL,NULL));
}
static const UTTestCase ut_cases[]={{"no retry color",legacy}};
