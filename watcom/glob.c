/* Open Watcom has no glob():  use the one from win32/ (from musl) */
#if ENABLE_WATCOM_DOS
/* DOS directory entries have no d_type:  always "unknown", so that
 * glob() looks at the file itself */
# include <dirent.h>
# define DT_UNKNOWN 0
# define DT_DIR     4
# define DT_REG     8
# define DT_LNK     10
# define d_type     d_name[0] * 0
# define __strchrnul strchrnul
#endif
#include "../win32/glob.c"
