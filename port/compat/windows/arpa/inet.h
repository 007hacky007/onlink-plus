// Sockets for terra on Windows, where they are no files.
#ifndef MOD_SOCKETS_H
#define MOD_SOCKETS_H

#include <winsock2.h>
#include <ws2tcpip.h>
#include <unistd.h>

#define close closesocket
#define ioctl( socket, request, value ) ioctlsocket ( socket, request, (u_long *) ( value ) )

#endif
