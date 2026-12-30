#include "turi.h"

#include "tstring.h"
#include "../talloc.h"

#include <string.h>

#define IsLetter(c) (((c) >= 'a' && (c) <= 'z') || ((c) >= 'A' && (c) <= 'Z'))
#define IsDigit(c) ((c) >= '0' && (c) <= '9')

static inline int TURIIsSchemeValid(const char *scheme)
{
	const char schemaExtraSymbols[] = "+.-";

	while (*scheme) {
		if (!IsLetter(*scheme) && !strchr(schemaExtraSymbols, *scheme)) return 0;
		scheme++;
	}

	return 1;
}

static inline int TURIIsHostValid(const char *host)
{
	if (!*host || *host == '[') return 0;
	if (IsLetter(*host) || IsDigit(*host) || *host == '_') {
		size_t count;
		size_t sum = 0;

		count = 1;
		host++;

		while (*host) {
			if (IsLetter(*host) || IsDigit(*host) || *host == '-') {
				if (count++ > 63) return 0;
			} else if (*host == '.') {
				sum += count;
				if (!count || sum > 252) return 0;
				count = 0;
			} else
				return 0;
			host++;
		}

		return 1;
	}

	return 0;
}

TURI TURIParse(const char *uri)
{
	TURI result = {0};
	char *ptr, *next;

	if (!uri) return result;

	result.scheme = result.uri = TStringCopy(uri);

	ptr = strchr(result.scheme, ':');
	if (!ptr) goto t_uri_parse_error;
	*ptr = 0;
	if (!*result.scheme || !TURIIsSchemeValid(result.scheme)) goto t_uri_parse_error;

	if (*++ptr == '/') {
		if (*++ptr == '/') {
			next = strchr(++ptr, '@');
			if (next) {
				*next = 0;
				result.username = ptr;
				ptr = strchr(result.username, ':');
				if (ptr) {
					*ptr = 0;
					result.password = ++ptr;
					if (!*result.password) goto t_uri_parse_error;
				}
				if (!*result.username) goto t_uri_parse_error;
				ptr = next + 1;
			}

			next = strchr(ptr, '/');
			if (!next) goto t_uri_parse_error;
			*next = 0;
			result.host = ptr;

			ptr = strchr(result.host, ':');
			if (ptr) {
				*ptr = 0;
				result.port = ++ptr;
				if (!*result.port) goto t_uri_parse_error;
			}
			if (!TURIIsHostValid(result.host)) goto t_uri_parse_error;
			ptr = next + 1;
		}
	}

	result.path = ptr;

	next = strchr(ptr, '?');
	if (next) {
		ptr = next + 1;
		result.query = ptr;
	}

	next = strchr(ptr, '#');
	if (next) result.fragment = next + 1;

	return result;

t_uri_parse_error:
	TURIClear(result);
	return result;
}

void TURIClear(TURI uri)
{
	TFree(uri.uri);
}

uint8 TURIIsURL(const char *uri)
{
	const char *ptr;

	if (!uri) return 0;

	ptr = strchr(uri, ':');
	return ptr && ptr[1] == '/' && ptr[2] == '/';
}
