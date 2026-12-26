#ifdef INCLUDE_SOCKET_COM
#define UT_CUSTOM_MOCK_getsockopt
static int kind, rc, probes;
#ifdef ODPLAT_WIN32
#define UT_CUSTOM_MOCK_WSAStartup
#define UT_CUSTOM_MOCK_WSACleanup
static int fail, cleanups;
int WSAAPI utm_WSAStartup(WORD version, LPWSADATA data)
{
   UT_ASSERT_EQ_UINT(MAKEWORD(1,1),version);
   UT_ASSERT(data);
   return fail;
}
int WSAAPI utm_WSACleanup(void)
{
   ++cleanups;
   return 0;
}
int PASCAL utm_getsockopt(SOCKET id, int level, int option, char FAR *value, int FAR *length)
#else
int utm_getsockopt(int id, int level, int option, void *value, socklen_t *length)
#endif
{
   ++probes;
   UT_ASSERT_EQ_UINT(42,id);
   UT_ASSERT_EQ_INT(SOL_SOCKET,level);
   UT_ASSERT_EQ_INT(SO_TYPE,option);
   UT_ASSERT_EQ_UINT(sizeof(int),*length);
   *(int *)value = kind;
   return rc;
}
#endif
static void classify(void)
{
#ifdef INCLUDE_SOCKET_COM
   kind = SOCK_STREAM;
   UT_ASSERT(utt_od_is_stream_socket(42));
   kind = SOCK_DGRAM;
   UT_ASSERT(!utt_od_is_stream_socket(42));
   kind = SOCK_STREAM;
   rc = -1;
   UT_ASSERT(!utt_od_is_stream_socket(42));
#ifdef ODPLAT_WIN32
   fail = 1;
   UT_ASSERT(!utt_od_is_stream_socket(42));
   UT_ASSERT_EQ_INT(3,cleanups);
#else
   UT_ASSERT(!utt_od_is_stream_socket((DWORD_PTR)-1));
#endif
   UT_ASSERT_EQ_INT(3,probes);
#else
   UT_ASSERT(!utt_od_is_stream_socket(42));
#endif
}
static const UTTestCase ut_cases[] = {{"borrowed communication endpoint",classify}};
