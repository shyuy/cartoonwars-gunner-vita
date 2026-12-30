/*
 * Rewrites the parts of Irrlicht's built-in GLSL shaders that vitaGL's GLSL to
 * Cg translator can't handle. The shaders are embedded in the game library.
 */
#include "game/shaders.h"

#include <stdlib.h>
#include <string.h>

static const struct { const char *from, *to; } fixes[] = {
    // Irrlicht sends these as ints. vitaGL only knows int and float uniforms.
    { "uniform bool ", "uniform int " },

    // The translator gives a varying array a single TEXCOORD, so that its other
    // elements overlap with the next varyings. Only elements 0 and 1 are used.
    { "varying vec4 varTexCoord[MAX_TEXTURE_UNITS];", "varying vec4 varTexCoord0; varying vec4 varTexCoord1;" },
    { "varying vec3 varLightVector[MAX_LIGHTS];", "varying vec3 varLightVector0; varying vec3 varLightVector1;" },
    { "varying vec4 varLightColor[MAX_LIGHTS];", "varying vec4 varLightColor0; varying vec4 varLightColor1;" },
    { "for(int i = 0; i < MAX_TEXTURE_UNITS; ++i)", "" },
    { "varTexCoord[i] = vec4(0.0);", "varTexCoord0 = vec4(0.0); varTexCoord1 = vec4(0.0);" },

    // "vector *= matrix" is not translated, "vector * matrix" is.
    { "varTexCoord[0] *= uTextureMatrix[0]", "varTexCoord0 = varTexCoord0 * uTextureMatrix[0]" },
    { "varTexCoord[1] *= uTextureMatrix[1]", "varTexCoord1 = varTexCoord1 * uTextureMatrix[1]" },

    { "varTexCoord[0]", "varTexCoord0" },
    { "varTexCoord[1]", "varTexCoord1" },
    { "varLightVector[0]", "varLightVector0" },
    { "varLightVector[1]", "varLightVector1" },
    { "varLightColor[0]", "varLightColor0" },
    { "varLightColor[1]", "varLightColor1" },
};

// Returns a new string, or NULL if out of memory. Frees `src`.
static char *replace_all(char *src, const char *from, const char *to) {
    size_t from_len = strlen(from), to_len = strlen(to), count = 0;
    for (const char *p = src; (p = strstr(p, from)); p += from_len) count++;
    if (!count) return src;

    char *res = malloc(strlen(src) + count * to_len + 1);
    if (res) {
        char *out = res;
        const char *in = src, *p;
        while ((p = strstr(in, from))) {
            memcpy(out, in, p - in);
            out += p - in;
            memcpy(out, to, to_len);
            out += to_len;
            in = p + from_len;
        }
        strcpy(out, in);
    }
    free(src);
    return res;
}

char *shader_fix_source(char *src) {
    for (size_t i = 0; src && i < sizeof(fixes) / sizeof(*fixes); i++)
        src = replace_all(src, fixes[i].from, fixes[i].to);
    return src;
}
