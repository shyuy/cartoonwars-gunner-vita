#ifndef GAME_SHADERS_H
#define GAME_SHADERS_H

// Takes ownership of `src` (malloc'ed). Returns a malloc'ed string or NULL.
char *shader_fix_source(char *src);

#endif
