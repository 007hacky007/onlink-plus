#include "thardware.h"

#include "../talloc.h"
#include "../utility/tstring.h"

#include <math.h>
#include <string.h>

#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>

// Puts a refresh rate at its place, from high to low.
// The size given to memmove counts entries, not bytes, so some of them are lost.
static inline void TResolutionAddRefreshRate(TResolution *context, uint16 refreshRate, int current)
{
	if (refreshRate > context->refreshRates[current - 1]) {
		int start = 0, end = current - 1;

		if (refreshRate < context->refreshRates[0]) {
			while (start != end) {
				int index = floor((start + end) * 0.5);
				if (refreshRate < context->refreshRates[index]) start = index + 1;
				else {
					end = index;
					if (index == start) break;
				}
			}
		} else
			start = 0;

		memmove(context->refreshRates + start + 1, context->refreshRates + start, current - start);
		context->refreshRates[start] = refreshRate;
	} else
		context->refreshRates[current] = refreshRate;
}

void TScreenEmpty(TScreen *context)
{
	TFree(context->name);
	TFree(context->description);

	if (context->supported) {
		TResolution *resolution = context->supported;

		while (resolution->refreshRates) {
			TFree(resolution->refreshRates);
			resolution++;
		}
		TFree(context->supported);
	}
}

TScreens *TScreensGetInf(void)
{
	TScreens *context = TAllocZero(sizeof(TScreens));

	if (context) {
		XRRScreenResources *screenRes;
		Display *dpy;
		uint16 i, j, count = 0, len;

		dpy = XOpenDisplay(":0");
		if (!dpy) return context;

		screenRes = XRRGetScreenResources(dpy, DefaultRootWindow(dpy));
		context->numScreens = screenRes->noutput;
		context->screens = TAllocZero(sizeof(TScreen) * context->numScreens);
		if (!context->screens) {
			XCloseDisplay(dpy);
			context->numScreens = 0;
			return context;
		}

		for (i = 0; i < screenRes->noutput; i++) {
			XRROutputInfo *output = XRRGetOutputInfo(dpy, screenRes, screenRes->outputs[i]);

			if (output->connection == RR_Connected) {
				XRRCrtcInfo *crtcInfo;
				Rotation rotation;
				TScreen *screen = context->screens + count;
				RRMode currentMode;
				uint16 rateIdx, rateSize, lastRefreshRate = 0, rate;

				len = 0;

				crtcInfo = XRRGetCrtcInfo(dpy, screenRes, output->crtc);
				currentMode = crtcInfo->mode;
				screen->dimensions.x = crtcInfo->x;
				screen->dimensions.y = crtcInfo->y;
				if (crtcInfo->rotation == RR_Rotate_90 || crtcInfo->rotation == RR_Rotate_270) {
					screen->dimensions.w = crtcInfo->height;
					screen->dimensions.h = crtcInfo->width;
				} else {
					screen->dimensions.w = crtcInfo->width;
					screen->dimensions.h = crtcInfo->height;
				}
				rotation = crtcInfo->rotation;
				XRRFreeCrtcInfo(crtcInfo);

				screen->name = TStringSCopy(output->name, output->nameLen + 1);

				screen->supported = TAlloc(sizeof(TResolution) * output->nmode);
				if (!screen->supported) {
					XRRFreeOutputInfo(output);
					XRRFreeScreenResources(screenRes);
					XCloseDisplay(dpy);
					context->numScreens = count;
					TScreensFree(context);
					return 0;
				}

				for (j = 0; j < output->nmode; j++) {
					XRRModeInfo *modeInfo = screenRes->modes + j;
					TResolution *res;

					rate = round((double) modeInfo->dotClock / ((double) modeInfo->vTotal * (double) modeInfo->hTotal));

					if (modeInfo->id == currentMode) {
						if (!rate) {
							XRRFreeOutputInfo(output);
							XRRFreeScreenResources(screenRes);
							XCloseDisplay(dpy);
							if (len && screen->supported[len - 1].width == modeInfo->width && screen->supported[len - 1].height == modeInfo->height) {
								res = screen->supported + len - 1;
								TFree(res->refreshRates);
								res->refreshRates = 0;
							}
							context->numScreens = count;
							TScreensFree(context);
							return 0;
						}
						screen->refreshRate = rate;
					} else if (!rate) continue;

					if (!len || screen->supported[len - 1].width != modeInfo->width || screen->supported[len - 1].height != modeInfo->height) {
						res = screen->supported + len++;
						res->refreshRates = TAlloc(sizeof(uint16) * 4);
						if (!res->refreshRates) {
							XRRFreeOutputInfo(output);
							XRRFreeScreenResources(screenRes);
							XCloseDisplay(dpy);
							context->numScreens = count;
							TScreensFree(context);
							return 0;
						}

						if (rotation == RR_Rotate_90 || rotation == RR_Rotate_270) {
							res->width = modeInfo->height;
							res->height = modeInfo->width;
						} else {
							res->width = modeInfo->width;
							res->height = modeInfo->height;
						}

						res->refreshRates[0] = rate;
						res->refreshRates[1] = 0;
						rateIdx = 1;
						rateSize = 4;
						lastRefreshRate = rate;
					} else if (rate != lastRefreshRate) {
						res = screen->supported + len - 1;
						if (rateIdx + 1 >= rateSize) {
							TPtr temp;
							rateSize += 4;
							temp = TRAlloc(res->refreshRates, sizeof(uint16) * rateSize);
							if (!temp) {
								XRRFreeOutputInfo(output);
								XRRFreeScreenResources(screenRes);
								XCloseDisplay(dpy);
								TFree(res->refreshRates);
								res->refreshRates = 0;
								context->numScreens = count;
								TScreensFree(context);
								return 0;
							}
							res->refreshRates = temp;
						}

						TResolutionAddRefreshRate(res, rate, rateIdx);
						rateIdx++;
						res->refreshRates[rateIdx] = 0;
						lastRefreshRate = rate;
					}
				}

				if (!len) {
					XRRFreeOutputInfo(output);
					XRRFreeScreenResources(screenRes);
					XCloseDisplay(dpy);
					TFree(screen->supported);
					screen->supported = 0;
					context->numScreens = count;
					TScreensFree(context);
					return 0;
				}

				if (output->nmode == len) screen->supported = TRAlloc(screen->supported, sizeof(TResolution) * (output->nmode + 1));
				memset(screen->supported + len, 0, sizeof(TResolution));
				count++;
			}

			XRRFreeOutputInfo(output);
		}

		if (!count) {
			context->numScreens = 0;
			TFree(context->screens);
			TFree(context);
			return 0;
		}

		if (count < context->numScreens) {
			context->numScreens = count;
			context->screens = TRAlloc(context->screens, sizeof(TScreen) * count);
		}

		XRRFreeScreenResources(screenRes);
		XCloseDisplay(dpy);
	}

	return context;
}

void TScreensFree(TScreens *context)
{
	if (context) {
		while (context->numScreens--) TScreenEmpty(context->screens + context->numScreens);
		TFree(context->screens);
		TFree(context);
	}
}
