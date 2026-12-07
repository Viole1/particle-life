#include "GLLoader.hpp"

#define GT_DEFINE(type, name) type name = nullptr;
GT_GL_FUNCS(GT_DEFINE)
#undef GT_DEFINE
PFNGLACTIVETEXTUREPROC gtActiveTexture = nullptr;

namespace gt {

bool loadGL() {
    bool ok = true;
#define GT_LOAD(type, name)                                                         \
    name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));                    \
    if (!name) {                                                                    \
        SDL_Log("Missing OpenGL function: %s", #name);                              \
        ok = false;                                                                 \
    }
    GT_GL_FUNCS(GT_LOAD)
#undef GT_LOAD
    gtActiveTexture = reinterpret_cast<PFNGLACTIVETEXTUREPROC>(SDL_GL_GetProcAddress("glActiveTexture"));
    ok = ok && gtActiveTexture;
    return ok;
}

}  // namespace gt
