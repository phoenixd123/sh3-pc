#ifdef __ANDROID__
#include "gl.h"
/* The Android launcher draws through SDL's renderer and calls no GL: no context is made and nothing is loaded
 * (the __ANDROID__ branch of gl.h has the ES entry points and the stand-ins). */
void gl_load(void) {}
#else
#define GL_LOADER_IMPL
#include "gl.h"
#include "../runtime/rt.h"

#define GL_DEFINE(type, name) type p_##name;
GL_FUNCS(GL_DEFINE)

/* glClipControl is OpenGL 4.5, and macOS tops out at 4.1 core: it is the one entry point allowed to be missing,
 * because the launcher only blits a texture (d3d8.c logs what its absence means for the game's renderer). */
void gl_load(void) {
#define GL_LOAD_FN(type, name) \
    if (!(p_##name = (type)SDL_GL_GetProcAddress(#name)) && strcmp(#name, "glClipControl")) rt_fatal("missing GL function " #name);
    GL_FUNCS(GL_LOAD_FN)
#undef GL_LOAD_FN
}
#endif /* __ANDROID__ */
