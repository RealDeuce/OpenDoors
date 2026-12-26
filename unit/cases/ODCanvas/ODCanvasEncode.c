static void encode(void)
{
   char bytes[4];
   UT_ASSERT_EQ_INT(1,utt_ODCanvasEncode(bytes,255,FALSE));
   UT_ASSERT((BYTE)bytes[0]==255);
   UT_ASSERT_EQ_INT(1,utt_ODCanvasEncode(bytes,'a',TRUE));
   UT_ASSERT_EQ_INT(2,utt_ODCanvasEncode(bytes,233,TRUE));
   UT_ASSERT(!memcmp(bytes,"\xc3\xa9",2));
   UT_ASSERT_EQ_INT(3,utt_ODCanvasEncode(bytes,0x20ac,TRUE));
   UT_ASSERT(!memcmp(bytes,"\xe2\x82\xac",3));
   UT_ASSERT_EQ_INT(4,utt_ODCanvasEncode(bytes,0x1f642,TRUE));
   UT_ASSERT(!memcmp(bytes,"\xf0\x9f\x99\x82",4));
}
static const UTTestCase ut_cases[]={{"raw or scalar",encode}};
