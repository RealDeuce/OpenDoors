#define UT_CUSTOM_MOCK_calloc
#define UT_CUSTOM_MOCK_free
static tODCanvas canvas;
static tODGlyph cells[24];
static int count,fail,freed;
void *utm_calloc(size_t n,size_t size)
{
   if(++count==fail) return NULL;
   if(n==1) return &canvas;
   UT_ASSERT(n==24 && size==sizeof(tODGlyph));
   return cells;
}
void utm_free(void *p){UT_ASSERT(p==&canvas); ++freed;}
static void extent(void)
{
   tODCanvas *c;
   UT_ASSERT(!utt_od_canvas_create(0,2));
   UT_ASSERT(!utt_od_canvas_create(4,0));
   UT_ASSERT(!utt_od_canvas_create(65535U,65535U));
   fail=1;
   UT_ASSERT(!utt_od_canvas_create(4,2));
   count=0;fail=2;
   UT_ASSERT(!utt_od_canvas_create(4,2));
   UT_ASSERT_EQ_INT(1,freed);
   c=utt_od_canvas_create(4,2);
   UT_ASSERT(c==&canvas && c->columns==4 && c->rows==2);
   UT_ASSERT(c->cells==cells && cells[7].scalar==' ' && cells[7].width==1);
}
static const UTTestCase ut_cases[]={{"grid allocation",extent}};
