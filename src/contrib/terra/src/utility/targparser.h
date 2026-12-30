#ifndef __TARGPARSER__
#define __TARGPARSER__

#include "../tdefine.h"

enum T_ARGUMENT_PARSER_ERROR {
	T_ARGPARSER_SWITCH_PATTERN_ALREADY_USED = 200,
	T_ARGPARSER_INVALID_NUMBER_OF_ARGUMENTS,
	T_ARGPARSER_INVALID_ARGUMENTS
};

#ifdef __cplusplus
extern "C" {
#endif

// Takes the arguments of main. There is one parser for the program.
void TArgParserInit(int argc, const char **argv);
void TArgParserDestroy(void);

// type: 'd', 'i', 'u', 'x', 'X', 'f', 'F', 'c' or a text for anything else.
// amount: a digit, '?' for one or none, anything else for all that follow.
// Gives the number of the argument, or 0xFF after an error.
uint8 TArgParserAddArgument(const char *name, uint8 type, uint8 amount, uint8 def, const char *help);

// Gives the number of the next argument that was used, or 0xFF at the end.
uint8 TArgParserNext(void);
// Gives the next value of that argument. The parser owns it.
TCPtr TArgParserNextParameter(void);

#ifdef __cplusplus
}
#endif

#endif
