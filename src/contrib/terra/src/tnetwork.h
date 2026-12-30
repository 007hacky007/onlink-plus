#ifndef __TNETWORK__
#define __TNETWORK__

#include "tdefine.h"
#include "io/tstream.h"

enum T_SOCKET_FLAGS {
	T_SOCKET_UDP = 1,
	T_SOCKET_NONBLOCKING = 2
};

typedef struct TSocket TSocket;

#ifdef __cplusplus
extern "C" {
#endif

// Loads what is at an http address. Nothing checks who answers.
TBuffer TNetworkGetResource(const char *uri);

TSocket *TSocketNew(void);
void TSocketFree(TSocket *context);
TStream *TSocketConnect(TSocket *context, const char *host, const char *port, int flags);
TStream *TSocketGetStream(TSocket *context);

TBuffer THTTPParseMessage(TSocket *socket);

#ifdef __cplusplus
}
#endif

#endif
