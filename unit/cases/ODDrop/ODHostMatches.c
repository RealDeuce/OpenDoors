static void matches(void)
{
   static tODTextRecord r;
   tODHostImage h;
   h.data=(BYTE *)"a\r\nb\n";
   h.size=5;
   r.line[0][0]='a';
   r.line[1][0]='b';
   r.count=2;
   UT_ASSERT(utt_ODHostMatches(&h,&r));
   h.size=4;
   UT_ASSERT(utt_ODHostMatches(&h,&r));
   h.size=3;
   UT_ASSERT(!utt_ODHostMatches(&h,&r));
   h.size=5;
   r.count=1;
   UT_ASSERT(!utt_ODHostMatches(&h,&r));
   h.data=(BYTE *)"a\032"; h.size=2;
   UT_ASSERT(!utt_ODHostMatches(&h,&r));
   r.line[0][1]=26;
   UT_ASSERT(utt_ODHostMatches(&h,&r));
   h.data=(BYTE *)"ab";
   UT_ASSERT(!utt_ODHostMatches(&h,&r));
   h.size=1;
   r.line[0][1]='b';
   UT_ASSERT(!utt_ODHostMatches(&h,&r));
   r.line[0][0]='x';
   UT_ASSERT(!utt_ODHostMatches(&h,&r));
}
static const UTTestCase ut_cases[] = {{"saved caller",matches}};
