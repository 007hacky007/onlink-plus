#ifndef __THARDWARE__
#define __THARDWARE__

#include "../tdefine.h"
#include "../math/trectangle.h"

typedef struct TResolution {
	uint32 width;
	uint32 height;
	uint16 *refreshRates;	// from high to low, ends with 0
} TResolution;

typedef struct {
	char *name;
	char *description;
	TRectanglei dimensions;
	uint16 refreshRate;
	TResolution *supported;	// ends with an entry without refresh rates
} TScreen;

typedef struct {
	size_t numScreens;
	TScreen *screens;
} TScreens;

#ifdef __cplusplus
extern "C" {
#endif

TScreens *TScreensGetInf(void);
void TScreenEmpty(TScreen *context);
void TScreensFree(TScreens *context);

#ifdef __cplusplus
}
#endif

#endif
