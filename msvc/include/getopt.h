/* The same getopt as for Open Watcom (from the MinGW.org project) */
#ifndef MSVC_GETOPT_H
#define MSVC_GETOPT_H 1
#include "../../watcom/include/getopt.h"
/* Open Watcom's C library declares these, Microsoft's doesn't */
extern int optind, opterr, optopt;
extern char *optarg;
#endif
