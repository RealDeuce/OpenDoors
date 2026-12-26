static void edit(void)
{
   static tODGlyph cells[6];
   tODCanvas c;
   tODGlyph g={65,1,7,7,0};
   int i;
   c.columns=6; c.rows=1; c.cells=cells;
   for(i=0;i<6;++i) cells[i]=g;
   UT_ASSERT(!utt_od_canvas_put(NULL,0,0,&g));
   UT_ASSERT(!utt_od_canvas_put(&c,0,0,NULL));
   UT_ASSERT(!utt_od_canvas_put(&c,6,0,&g));
   UT_ASSERT(!utt_od_canvas_put(&c,0,1,&g));
#define PUT(n) utt_od_canvas_put(&c,n,0,&g)
   g.width=0; UT_ASSERT(!PUT(0));
   g.width=3; UT_ASSERT(!PUT(0));
   g.width=2; UT_ASSERT(!PUT(5));
   g.scalar=27; UT_ASSERT(!PUT(0));
   g.scalar=127; UT_ASSERT(!PUT(0));
   g.scalar=160; UT_ASSERT(PUT(4));
   g.scalar=0xd800; UT_ASSERT(!PUT(0));
   g.scalar=0x110000; UT_ASSERT(!PUT(0));
   g.scalar=0xe001; UT_ASSERT(PUT(2));
   g.scalar=0x1f642; UT_ASSERT(PUT(3));
   UT_ASSERT(cells[2].scalar==' ' && cells[5].scalar==' ');
   UT_ASSERT(cells[3].width==2 && cells[4].width==0);
   g.width=1; g.scalar='X'; UT_ASSERT(PUT(3));
   UT_ASSERT(cells[3].scalar=='X' && cells[4].width==1);
   UT_ASSERT(PUT(5));
}
static const UTTestCase ut_cases[]={{"bounds and overlapping wide cells",edit}};
