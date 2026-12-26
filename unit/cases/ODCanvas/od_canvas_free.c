#define UT_CUSTOM_MOCK_free
static tODCanvas canvas;
static tODGlyph cell;
static int count;
void utm_free(void *p){UT_ASSERT(p==(count ? (void *)&canvas : (void *)&cell)); ++count;}
static void release(void)
{
   canvas.cells=&cell;
   utt_od_canvas_free(NULL);
   utt_od_canvas_free(&canvas);
   UT_ASSERT_EQ_INT(2,count);
}
static const UTTestCase ut_cases[]={{"release frame history",release}};
