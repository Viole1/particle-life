#pragma once
// Minimal OpenGL 3.3 core function loader on top of SDL.
#include <SDL.h>
#include <SDL_opengl.h>

#define GT_GL_FUNCS(X)                                              \
    X(PFNGLCREATESHADERPROC, glCreateShader)                        \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                        \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                      \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                          \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                        \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                      \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                        \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                          \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                        \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)              \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                            \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                      \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)            \
    X(PFNGLUNIFORM1IPROC, glUniform1i)                              \
    X(PFNGLUNIFORM1FPROC, glUniform1f)                              \
    X(PFNGLUNIFORM2FPROC, glUniform2f)                              \
    X(PFNGLUNIFORM3FPROC, glUniform3f)                              \
    X(PFNGLUNIFORM4FPROC, glUniform4f)                              \
    X(PFNGLUNIFORM3FVPROC, glUniform3fv)                            \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                  \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                  \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)            \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                            \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                            \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                      \
    X(PFNGLBUFFERDATAPROC, glBufferData)                            \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)  \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)          \
    X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor)          \
    X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced)          \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers)                  \
    X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer)                  \
    X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)            \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D)        \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus)

#define GT_DECLARE(type, name) extern type name;
GT_GL_FUNCS(GT_DECLARE)
#undef GT_DECLARE
// glActiveTexture is already declared as a prototype in SDL_opengl.h (GL 1.3), hence the separate name
extern PFNGLACTIVETEXTUREPROC gtActiveTexture;

namespace gt {
// Requires an active GL context. Returns false and logs if anything is missing.
bool loadGL();
}  // namespace gt
