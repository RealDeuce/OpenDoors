#define UT_CUSTOM_MOCK_od_unicode_to_cp437
int ODCALL utm_od_unicode_to_cp437(DWORD v)
{
   if(v==233) return 130;
   return -1;
}
static void project(void)
{
   tODGlyph g={233,1,14,222,128};
   tODGlyph r;
#define PROJECT(flags,last) utt_ODCanvasProject(&g,flags,last,&r)
   PROJECT(0,FALSE);
   UT_ASSERT(r.scalar==130 && r.attribute==14 && !r.foreground);
   PROJECT(OD_CANVAS_UTF8|OD_CANVAS_INDEXED,TRUE);
   UT_ASSERT(r.scalar==233 && r.foreground==222 && !r.attribute);
   g.scalar=0x4e01; g.width=2;
   PROJECT(OD_CANVAS_UTF8|OD_CANVAS_WIDE,FALSE);
   UT_ASSERT(r.width==2 && r.scalar==g.scalar);
   PROJECT(OD_CANVAS_UTF8|OD_CANVAS_WIDE,TRUE);
   UT_ASSERT(r.width==1 && r.scalar==' ');
   PROJECT(OD_CANVAS_UTF8,FALSE);
   UT_ASSERT(r.width==1 && r.scalar=='?');
   PROJECT(0,FALSE);
   UT_ASSERT(r.width==1 && r.scalar=='?');
   g.width=0;
   PROJECT(0,FALSE);
   UT_ASSERT(r.width==1 && r.scalar==' ');
   PROJECT(OD_CANVAS_UTF8|OD_CANVAS_WIDE,TRUE);
   UT_ASSERT(!r.width);
   g.width=1;
   PROJECT(0,FALSE);
   UT_ASSERT(r.scalar=='?');
}
static const UTTestCase ut_cases[]={{"glyph projection",project}};
