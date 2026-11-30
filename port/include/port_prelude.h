/* port/include/port_prelude.h -- included ahead of every source of the game (-include). Visual C++ 7
   had no built-in wchar_t: it was unsigned short, and the game's code mixes the two names. The port
   compiles the C++ with clang's -fno-wchar and gives the name here. */
#ifndef PORT_PRELUDE_H
#define PORT_PRELUDE_H
#if defined(__cplusplus) && !defined(_WCHAR_T_DEFINED)
typedef unsigned short wchar_t;
#define _WCHAR_T_DEFINED
#endif
#endif
