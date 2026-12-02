/* Loaded only by clangd (see ..\.clangd); not used by the Watcom compiler.
   Replaces Watcom's ":>" base operator, which clang cannot parse. */
#include "C:/WC19/H/i86.h"

#undef MK_FP
#define MK_FP(__s,__o) ((void *)(((unsigned long)(unsigned short)(__s) << 16) | (unsigned short)(__o)))
