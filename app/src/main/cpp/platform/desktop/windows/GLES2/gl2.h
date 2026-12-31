#pragma once

// Windows has no OpenGL ES, so the renderer's <GLES2/gl2.h> resolves to this:
// desktop OpenGL 2.1, with everything newer than 1.1 loaded at run time.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <SDL_opengl.h>

// <windows.h>, which that pulls in, still defines these as macros.
#undef near
#undef far

#define ARCADEHUB_GL_FUNCTIONS(X)                                 \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture)                    \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                      \
    X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation)          \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                          \
    X(PFNGLBUFFERDATAPROC, glBufferData)                          \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData)                    \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                    \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                    \
    X(PFNGLCREATESHADERPROC, glCreateShader)                      \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                    \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                    \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                      \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                          \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                      \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                        \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)          \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                        \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                      \
    X(PFNGLUNIFORM2FPROC, glUniform2f)                            \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                          \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)

#define ARCADEHUB_GL_DECLARE(type, name) extern type arcade_##name;
ARCADEHUB_GL_FUNCTIONS(ARCADEHUB_GL_DECLARE)
#undef ARCADEHUB_GL_DECLARE

// Call once a context is current.
bool loadGlFunctions();

#define glActiveTexture arcade_glActiveTexture
#define glAttachShader arcade_glAttachShader
#define glBindAttribLocation arcade_glBindAttribLocation
#define glBindBuffer arcade_glBindBuffer
#define glBufferData arcade_glBufferData
#define glBufferSubData arcade_glBufferSubData
#define glCompileShader arcade_glCompileShader
#define glCreateProgram arcade_glCreateProgram
#define glCreateShader arcade_glCreateShader
#define glDeleteBuffers arcade_glDeleteBuffers
#define glDeleteProgram arcade_glDeleteProgram
#define glDeleteShader arcade_glDeleteShader
#define glEnableVertexAttribArray arcade_glEnableVertexAttribArray
#define glGenBuffers arcade_glGenBuffers
#define glGetProgramiv arcade_glGetProgramiv
#define glGetShaderiv arcade_glGetShaderiv
#define glGetUniformLocation arcade_glGetUniformLocation
#define glLinkProgram arcade_glLinkProgram
#define glShaderSource arcade_glShaderSource
#define glUniform2f arcade_glUniform2f
#define glUseProgram arcade_glUseProgram
#define glVertexAttribPointer arcade_glVertexAttribPointer
