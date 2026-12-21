/* nk_cfg.h - one place for the Nuklear options, so every file that includes
 * nuklear.h sees the same structures. */
#ifndef BS_NK_CFG_H
#define BS_NK_CFG_H
#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_IO
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#include "../../third_party/nuklear/nuklear.h"
#endif
