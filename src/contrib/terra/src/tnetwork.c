#include "tnetwork.h"

#include "talloc.h"
#include "utility/tstring.h"
#include "utility/ttokenizer.h"
#include "utility/turi.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

typedef TBuffer (*TNetworkSchemeHandlerFunction)(TSocket *, TURI);

TBuffer TNetworkSchemeHTTP(TSocket *socket, TURI uri);

TBuffer TNetworkGetResource(const char *uri)
{
	TBuffer result = {0};
	TURI parsedURI;

	parsedURI = TURIParse(uri);

	if (parsedURI.uri) {
		TNetworkSchemeHandlerFunction handler = 0;
		TSocket *socket;

		if (!strcmp(parsedURI.scheme, "http")) {
			handler = TNetworkSchemeHTTP;
			if (!parsedURI.port) parsedURI.port = "80";
		}

		if (handler) {
			socket = TSocketNew();
			TSocketConnect(socket, parsedURI.host, parsedURI.port, 0);
			result = handler(socket, parsedURI);
			TSocketFree(socket);
		}

		TURIClear(parsedURI);
	}

	return result;
}

struct TSocket {
	int sockfd;
	char *host;
	TStream *stream;
};

TSocket *TSocketNew(void)
{
	return TAllocZero(sizeof(TSocket));
}

void TSocketFree(TSocket *context)
{
	if (context) {
		close(context->sockfd);
		TStreamFree(context->stream);
		TFree(context->host);
		TFree(context);
	}
}

TStream *TSocketConnect(TSocket *context, const char *host, const char *port, int flags)
{
	if (context) {
		char hostIP[INET6_ADDRSTRLEN];
		int connected;
		struct addrinfo *result, *ptr, hint;

		if (context->sockfd) return context->stream;

		memset(&hint, 0, sizeof(hint));
		hint.ai_flags = AI_ADDRCONFIG;
		hint.ai_family = AF_UNSPEC;
		if (flags & T_SOCKET_UDP) {
			hint.ai_socktype = SOCK_DGRAM;
			hint.ai_protocol = IPPROTO_UDP;
		} else {
			hint.ai_socktype = SOCK_STREAM;
			hint.ai_protocol = IPPROTO_TCP;
		}

		result = 0;

		if (getaddrinfo(host, port, &hint, &result)) return 0;

		ptr = result;
		do {
			context->sockfd = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
			if (context->sockfd == -1) {
				close(context->sockfd);
				ptr = ptr->ai_next;
				continue;
			}
			connected = connect(context->sockfd, ptr->ai_addr, ptr->ai_addrlen);
			if (connected) {
				close(context->sockfd);
				ptr = ptr->ai_next;
				continue;
			}
			break;
		} while (ptr);

		if (!ptr) {
			freeaddrinfo(result);
			return 0;
		}

		// Right for IPv4 only. For IPv6 the text is wrong.
		inet_ntop(ptr->ai_family, &((struct sockaddr_in *) ptr->ai_addr)->sin_addr, hostIP, sizeof(hostIP));
		freeaddrinfo(result);

		context->host = TStringCopy(hostIP);

		if (flags & T_SOCKET_NONBLOCKING) {
			int iMode = 1;
			ioctl(context->sockfd, FIONBIO, &iMode);
		}

		return TSocketGetStream(context);
	}

	return 0;
}

static size_t TStreamSocketSize(TStreamContent *content) { return 0; }

unsigned char TStreamSocketEOF(TStreamContent *content)
{
	char buffer;
	TSocket *socket = (TSocket *) content;

	return recv(socket->sockfd, &buffer, 1, MSG_PEEK) == 0;
}

static size_t TStreamSocketRead(TStreamContent *content, TPtr buffer, size_t size)
{
	TSocket *socket = (TSocket *) content;

	return recv(socket->sockfd, buffer, size, 0);
}

static size_t TStreamSocketWrite(TStreamContent *content, TCPtr buffer, size_t size)
{
	TSocket *socket = (TSocket *) content;

	return send(socket->sockfd, buffer, size, 0);
}

static TStreamOps TStreamSocketOps = {
	TStreamSocketSize,
	0,
	0,
	TStreamSocketEOF,
	TStreamSocketRead,
	TStreamSocketWrite,
	0
};

TStream *TSocketGetStream(TSocket *context)
{
	if (!context->stream) context->stream = TStreamFromContent(context, &TStreamSocketOps, 0);
	return context->stream;
}

TBuffer THTTPParseMessage(TSocket *socket)
{
	TStream *stream;
	TTokenizer *tokenizer;
	const unsigned char *token;
	unsigned char *ptr;
	char separator, prevSeparator;
	TBuffer result = {0, 0}, remaining;
	size_t size = 0, sizeRead;

	stream = TSocketGetStream(socket);

	tokenizer = TTokenizerNew(stream, 0);
	TTokenizerSkipEmpty(tokenizer, 0);
	TTokenizerSetSeparators(tokenizer, "\r\n:");

	token = TTokenizerNext(tokenizer, &separator);

	// The first line has to be like "HTTP/1.1 200 OK".
	if (!*token || separator != '\r' || strncmp(strchr((const char *) token, ' ') + 1, "200", 3)) {
		TTokenizerFree(tokenizer);
		return result;
	}

	prevSeparator = separator;
	while ((token = TTokenizerNext(tokenizer, &separator))) {
		if (separator == ':') {
			if (!strcmp((const char *) token, "Content-Length")) {
				token = TTokenizerNext(tokenizer, &separator);
				size = strtoul((const char *) token + 1, 0, 0);
			} else
				TTokenizerJump(tokenizer, '\r');
		} else if (prevSeparator == '\n' && separator == '\r') {
			TTokenizerNext(tokenizer, &separator);
			break;
		}
		prevSeparator = separator;
	}

	if (!size) {
		TTokenizerFree(tokenizer);
		return result;
	}

	result.data = TAlloc(size);
	result.size = size;
	remaining = TTokenizerGetBuffer(tokenizer);
	memcpy(result.data, remaining.data, remaining.size);

	ptr = result.data + remaining.size;
	size -= remaining.size;
	while ((sizeRead = TStreamReadBlock(stream, ptr, size)) != size) {
		if (!sizeRead) break;
		ptr += sizeRead;
		size -= sizeRead;
	}

	TTokenizerFree(tokenizer);
	return result;
}

TBuffer TNetworkSchemeHTTP(TSocket *socket, TURI uri)
{
	const char request[] = "GET /%s HTTP/1.1\r\nHost: %s\r\n\r\n";
	size_t bufSize = strlen(uri.path) + strlen(uri.host) + sizeof(request) - 4;
	unsigned char *buffer = TAllocZero(bufSize);

	snprintf((char *) buffer, bufSize, request, uri.path, uri.host);
	TStreamWriteBlock(socket->stream, buffer, bufSize);
	TFree(buffer);

	return THTTPParseMessage(socket);
}
