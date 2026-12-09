/* sys/param.h replacement for Open Watcom */
#ifndef WATCOM_SYS_PARAM_H
#define WATCOM_SYS_PARAM_H 1
#include <limits.h>
#ifndef MAXPATHLEN
# define MAXPATHLEN PATH_MAX
#endif
#ifndef MAXSYMLINKS
# define MAXSYMLINKS 20
#endif
#ifndef MIN
# define MIN(a,b) (((a) < (b)) ? (a) : (b))
# define MAX(a,b) (((a) > (b)) ? (a) : (b))
#endif
#endif
