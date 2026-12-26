/* Probing before startup must leave both endpoints available. */
#ifdef _WIN32
#include "windows_socket_pair.h"
#else
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>
#endif
#include <OpenDoor.h>

int main(void)
{
   char ch;
#ifdef _WIN32
   SOCKET stream, peer;
   HANDLE file = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ, NULL,
      OPEN_EXISTING, 0, NULL);
   if(file == INVALID_HANDLE_VALUE || !ODTestCreateSocketPair(&stream,&peer))
      return 1;
   if(od_is_stream_socket((DWORD_PTR)file) || !CloseHandle(file)) return 2;
#else
   int pair[2], stream, peer;
   int file = open("/dev/null", O_RDONLY);
   if(file < 0 || socketpair(AF_UNIX, SOCK_STREAM, 0, pair)) return 1;
   if(od_is_stream_socket((DWORD_PTR)file) || close(file)) return 2;
   stream = pair[0];
   peer = pair[1];
#endif
   if(!od_is_stream_socket((DWORD_PTR)stream)) return 3;
   if(send(stream,"!",1,0) != 1 || recv(peer,&ch,1,0) != 1 || ch != '!') return 4;
#ifdef _WIN32
   closesocket(stream);
   closesocket(peer);
   WSACleanup();
#else
   close(stream);
   close(peer);
#endif
   return 0;
}
