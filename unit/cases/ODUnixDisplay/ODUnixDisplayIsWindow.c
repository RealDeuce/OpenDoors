#define UT_CUSTOM_MOCK_ODUnixDisplayIsTTY
static int tty;

int utm_ODUnixDisplayIsTTY(void)
{
   return tty;
}

static void window_owns_grid(void)
{
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayIsWindow());
   pLocalConsole = (tODDisplayConsole *)1;
   tty = 1;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayIsWindow());
   tty = 0;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayIsWindow());
   pLocalConsole = NULL;
   DisplayChild = 42;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayIsWindow());
}

static const UTTestCase ut_cases[] = {
   {"in-process and helper windows", window_owns_grid}
};
