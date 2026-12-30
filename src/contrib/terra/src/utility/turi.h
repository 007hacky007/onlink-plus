#ifndef __TURI__
#define __TURI__

#include "../tdefine.h"

// The parts of an address. All of them point into one text, uri.
typedef struct TURI {
	const char *scheme;
	const char *username;
	const char *password;
	const char *host;
	const char *path;
	const char *port;
	const char *query;
	const char *fragment;
	char *uri;
} TURI;

#ifdef __cplusplus
extern "C" {
#endif

TURI TURIParse(const char *uri);
void TURIClear(TURI uri);

uint8 TURIIsURL(const char *uri);

#ifdef __cplusplus
}
#endif

#endif
