#include <SDL.h>

#include <string>

#include "GLES2/gl2.h"

#define ARCADEHUB_GL_DEFINE(type, name) type arcade_##name = nullptr;
ARCADEHUB_GL_FUNCTIONS(ARCADEHUB_GL_DEFINE)
#undef ARCADEHUB_GL_DEFINE

namespace {

PFNGLSHADERSOURCEPROC driverShaderSource = nullptr;

// Desktop GLSL has no precision qualifiers: take them out of the ES shaders.
void APIENTRY shaderSource(GLuint shader, GLsizei count, const GLchar* const* strings, const GLint*) {
    std::string source = "#define lowp\n#define mediump\n#define highp\n";
    for (GLsizei i = 0; i < count; ++i) source += strings[i];
    const std::string precision = "precision mediump float;";
    const size_t at = source.find(precision);
    if (at != std::string::npos) source.erase(at, precision.size());
    const GLchar* text = source.c_str();
    driverShaderSource(shader, 1, &text, nullptr);
}

}  // namespace

bool loadGlFunctions() {
    bool ok = true;
#define ARCADEHUB_GL_LOAD(type, name)                                   \
    arcade_##name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name)); \
    ok = ok && arcade_##name;
    ARCADEHUB_GL_FUNCTIONS(ARCADEHUB_GL_LOAD)
#undef ARCADEHUB_GL_LOAD
    driverShaderSource = arcade_glShaderSource;
    arcade_glShaderSource = shaderSource;
    return ok;
}
