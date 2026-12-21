/* sokol_impl.c - compiles the window libraries once: sokol (window, input,
 * graphics: Metal on macOS, Direct3D 11 on Windows, OpenGL on Linux) and
 * Nuklear (the widgets). The backend is chosen by the build script with
 * -DSOKOL_METAL, -DSOKOL_D3D11 or -DSOKOL_GLCORE. On macOS this file is
 * compiled through sokol_impl.m, as Objective-C. Third-party code: built
 * without our warning flags. */
#define SOKOL_IMPL
#include "../../third_party/sokol/sokol_log.h"
#include "../../third_party/sokol/sokol_app.h"
#include "../../third_party/sokol/sokol_gfx.h"
#include "../../third_party/sokol/sokol_glue.h"
#define NK_IMPLEMENTATION
#include "nk_cfg.h"
#include "../../third_party/sokol/util/sokol_nuklear.h"
