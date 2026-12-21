static tPortInfo port;
static BYTE ut_data[3] = {1, 0, 3};
static INT n;
#define TRY_SEND() utt_ODComSendSome(ODPTR2HANDLE(&port, tPortInfo), ut_data, 3, &n)

static void invalid_ports(void)
{
   memset(&port, 0, sizeof(port)); n = 9;
   UT_ASSERT_EQ_INT(kODRCInvalidCall, TRY_SEND());
   UT_ASSERT_EQ_INT(0, n);
   port.bIsOpen = TRUE;
   UT_ASSERT_EQ_INT(kODRCUnsupported, TRY_SEND());
}
#ifdef INCLUDE_SOCKET_COM
#define UT_CUSTOM_MOCK_ODComSendSocket
tODResult utm_ODComSendSocket(tPortInfo *p, const BYTE *buf, INT size, INT *sent)
{
   UT_ASSERT_EQ_PTR(&port, p); UT_ASSERT_EQ_PTR(ut_data, buf);
   UT_ASSERT_EQ_INT(3, size); *sent = 2; return kODRCSuccess;
}
static void socket_output(void)
{
   port.bIsOpen = TRUE; port.Method = kComMethodSocket;
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(2, n);
}
#endif
#ifdef ODPLAT_NIX
static int error_code, flags, fd, set_calls, fail_set, write_result, flush_error;
#define UT_ERRNO_STORAGE error_code
#include "../unix_errno_mock.h"
#define UT_CUSTOM_MOCK_fcntl
#define UT_CUSTOM_MOCK_write
#define UT_CUSTOM_MOCK_fflush
int utm_fcntl(int descriptor, int cmd, ...)
{
   va_list ap;
   UT_ASSERT_EQ_INT(fd, descriptor);
   if(cmd == F_GETFL) return flags;
   UT_ASSERT_EQ_INT(F_SETFL, cmd);
   va_start(ap, cmd);
   UT_ASSERT_EQ_INT(set_calls % 2 ? flags : flags | O_NONBLOCK, va_arg(ap, int));
   va_end(ap);
   return ++set_calls == fail_set ? -1 : 0;
}
ssize_t utm_write(int descriptor, const void *buf, size_t size)
{
   UT_ASSERT_EQ_INT(fd, descriptor); UT_ASSERT_EQ_PTR(ut_data, buf);
   UT_ASSERT_EQ_INT(3, size); return write_result;
}
int utm_fflush(FILE *stream) { UT_ASSERT_EQ_PTR(stdout, stream); return flush_error; }
static void descriptor_output(void)
{
   port.bIsOpen = TRUE; port.Method = kComMethodStdIO;
   fd = STDOUT_FILENO; flags = set_calls = fail_set = flush_error = 0;
   write_result = 2;
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(2, n);
   UT_ASSERT_EQ_INT(2, set_calls);
   flush_error = -1;
   UT_ASSERT_EQ_INT(kODRCGeneralFailure, TRY_SEND()); UT_ASSERT_EQ_INT(0, n);
   UT_ASSERT_EQ_INT(4, set_calls);
   port.bUsingClientsHandle = TRUE; fd = port.socket = 72;
   flags = O_NONBLOCK; write_result = -1; error_code = EINTR;
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(0, n);
   error_code = EAGAIN; UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND());
   error_code = EIO; UT_ASSERT_EQ_INT(kODRCGeneralFailure, TRY_SEND());
   write_result = 0; UT_ASSERT_EQ_INT(kODRCGeneralFailure, TRY_SEND());
   UT_ASSERT_EQ_INT(4, set_calls);
   flags = -1; UT_ASSERT_EQ_INT(kODRCGeneralFailure, TRY_SEND());
   flags = 0; fail_set = 5; UT_ASSERT_EQ_INT(kODRCGeneralFailure, TRY_SEND());
   set_calls = 0; fail_set = 2; write_result = 1;
   UT_ASSERT_EQ_INT(kODRCGeneralFailure, TRY_SEND()); UT_ASSERT_EQ_INT(1, n);
}
#endif
#ifdef INCLUDE_WIN32_COM
#define UT_CUSTOM_MOCK_GetCommTimeouts
#define UT_CUSTOM_MOCK_SetCommTimeouts
#define UT_CUSTOM_MOCK_WriteFile
static int fail_step, step;
BOOL WINAPI utm_GetCommTimeouts(HANDLE dev, LPCOMMTIMEOUTS t)
{
   UT_ASSERT_EQ_PTR(port.hCommDev, dev); memset(t, 0, sizeof(*t));
   t->WriteTotalTimeoutConstant = 42; return ++step != fail_step;
}
BOOL WINAPI utm_SetCommTimeouts(HANDLE dev, LPCOMMTIMEOUTS t)
{
   UT_ASSERT_EQ_PTR(port.hCommDev, dev);
   UT_ASSERT_EQ_UINT(step == 1 ? 1 : 42, t->WriteTotalTimeoutConstant);
   return ++step != fail_step;
}
BOOL WINAPI utm_WriteFile(HANDLE dev, LPCVOID buf, DWORD size, LPDWORD written,
   LPOVERLAPPED ov)
{
   UT_ASSERT_EQ_PTR(port.hCommDev, dev); UT_ASSERT_EQ_PTR(ut_data, buf);
   UT_ASSERT_EQ_UINT(3, size); UT_ASSERT_NULL(ov);
   *written = 2; return ++step != fail_step;
}
static void serial_output(void)
{
   port.bIsOpen = TRUE; port.Method = kComMethodWin32;
   port.hCommDev = (HANDLE)(DWORD_PTR)22;
   for(fail_step = 0; fail_step <= 4; ++fail_step)
   {
      step = 0;
      UT_ASSERT_EQ_INT(fail_step ? kODRCGeneralFailure : kODRCSuccess, TRY_SEND());
      UT_ASSERT_EQ_INT(step == 4 ? 2 : 0, n);
      if(fail_step == 3) UT_ASSERT_EQ_INT(4, step);
   }
}
#endif
#ifdef INCLUDE_UART_COM
#define UT_CUSTOM_MOCK_UTInp
#define UT_CUSTOM_MOCK_UTOutp
#define UT_CUSTOM_MOCK_UTDisable
#define UT_CUSTOM_MOCK_UTEnable
static BYTE ut_tx_queue[4];
static unsigned ut_disable_calls;
static unsigned ut_enable_calls;
static unsigned ut_port_writes;
#ifdef __TURBOC__
int
#else
unsigned
#endif
utm_UTInp(unsigned port)
{
   UT_ASSERT_EQ_UINT((unsigned)nIntEnableRegAddr, port); return(1);
}
#ifdef __TURBOC__
int
#else
unsigned
#endif
utm_UTOutp(unsigned port, unsigned value)
{
   UT_ASSERT_EQ_UINT((unsigned)nIntEnableRegAddr, port);
   UT_ASSERT_EQ_UINT(1 | THRE, value); ++ut_port_writes; return(value);
}
void utm_UTDisable(void) { ++ut_disable_calls; }
void utm_UTEnable(void) { ++ut_enable_calls; }
static void uart_output(void)
{
   port.bIsOpen = TRUE; port.Method = kComMethodUART;
   pbtTXQueue = ut_tx_queue; nTXQueueSize = 4; nTXInIndex = 3; nTXChars = 2;
   ut_port_writes = 0;
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(2, n);
   UT_ASSERT_EQ_INT(1, ut_tx_queue[3]); UT_ASSERT_EQ_INT(0, ut_tx_queue[0]);
   UT_ASSERT_EQ_INT(1, nTXInIndex); UT_ASSERT_EQ_INT(4, nTXChars);
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(0, n);
   nTXChars = 0;
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(3, n);
   UT_ASSERT_EQ_UINT(2, ut_port_writes);
}
#endif
#ifdef INCLUDE_FOSSIL_COM
#ifdef ODPLAT_DOS32
#define UT_CUSTOM_MOCK_OD32FossilSendBlock
#define UT_CUSTOM_MOCK_OD32FossilSendByte
static int block_count;
static BOOL byte_ready;
INT utm_OD32FossilSendBlock(BYTE number, tOD32FossilBuffer *fossil,
   const BYTE *buf, INT size)
{
   UT_ASSERT_EQ_INT(2, number); UT_ASSERT_EQ_PTR(&port.FossilBuffer, fossil);
   UT_ASSERT_EQ_PTR(ut_data, buf); UT_ASSERT_EQ_INT(3, size); return block_count;
}
BOOL utm_OD32FossilSendByte(BYTE number, BYTE value)
{
   UT_ASSERT_EQ_INT(2, number); UT_ASSERT_EQ_INT(1, value); return byte_ready;
}
#endif
static void fossil_output(void)
{
   port.bIsOpen = TRUE; port.Method = kComMethodFOSSIL; port.btPort = 2;
#ifdef ODPLAT_DOS32
   block_count = -1; byte_ready = FALSE;
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(0, n);
   byte_ready = TRUE;
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(1, n);
   block_count = 2;
#else
   ASM mov ah, 0xfc
   ASM mov al, 2
   ASM int 0x14
#endif
   UT_ASSERT_EQ_INT(kODRCSuccess, TRY_SEND()); UT_ASSERT_EQ_INT(2, n);
}
#endif
static const UTTestCase ut_cases[] = {
   {"port guards", invalid_ports},
#ifdef INCLUDE_SOCKET_COM
   {"socket", socket_output},
#endif
#ifdef INCLUDE_STDIO_COM
   {"descriptor", descriptor_output},
#endif
#ifdef INCLUDE_WIN32_COM
   {"serial", serial_output},
#endif
#ifdef INCLUDE_UART_COM
   {"UART", uart_output},
   {"FOSSIL", fossil_output},
#endif
};
