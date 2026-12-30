/*
 * Display diagnostics, only built with -DFRAME_DIAG=ON.
 *
 * The linker redirects the calls below here (--wrap). For a few chosen frames
 * they are written to DATA_PATH/diag/frames.log, and the picture handed to the
 * display is saved next to it as raw 960x544 RGBA.
 */

#include <psp2/gxm.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/clib.h>
#include <stdarg.h>
#include <stdbool.h>
#include <string.h>
#include <vitaGL.h>

#define DIR DATA_PATH "diag/"

static const int picked[] = { 1, 2, 10, 40, 100, 200, 400, 800 };
static char buf[96 * 1024];
static int len;
static int frame = 1;           // frame being drawn
static volatile int shown;      // frames that reached the display callback
static int n_clear, n_elements, n_arrays, n_gxm, n_begin;
static const void *attr[16];

static bool is_picked(int n) {
    for (unsigned i = 0; i < sizeof(picked) / sizeof(*picked); i++)
        if (picked[i] == n) return true;
    return false;
}

static void put(const char *fmt, ...) {
    if (len > (int)sizeof(buf) - 512) return;
    va_list va;
    va_start(va, fmt);
    int n = sceClibVsnprintf(buf + len, 512, fmt, va);
    va_end(va);
    if (n > 0) len += n < 512 ? n : 511;
}

#define LOG(...) do { if (is_picked(frame)) put(__VA_ARGS__); } while (0)

static void flush_log(void) {
    SceUID fd = sceIoOpen(DIR "frames.log", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
    if (fd >= 0) {
        sceIoWrite(fd, buf, len);
        sceIoClose(fd);
    }
    len = 0;
}

// Runs on the display queue's thread, once the GPU is done with the frame.
static void on_display(void *fb) {
    int n = ++shown;
    if (!is_picked(n)) return;
    char path[128];
    sceClibSnprintf(path, sizeof(path), DIR "frame_%04d.raw", n);
    SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    if (fd < 0) return;
    sceIoWrite(fd, fb, 960 * 544 * 4);
    sceIoClose(fd);
}

void framediag_init(void) {
    sceIoMkdir(DIR, 0777);
    sceIoRemove(DIR "frames.log");
    put("start\n");
    flush_log();
    vglSetDisplayCallback(on_display);
}

void framediag_swapped(void) {
    if (is_picked(frame)) {
        put("frame %d end: clear %d, elements %d, arrays %d, gxm draws %d, scenes %d, shown so far %d\n",
            frame, n_clear, n_elements, n_arrays, n_gxm, n_begin, shown);
    }
    if (len) flush_log();
    frame++;
    n_clear = n_elements = n_arrays = n_gxm = n_begin = 0;
}

int __real_sceGxmBeginScene(SceGxmContext *, unsigned int, const SceGxmRenderTarget *, const SceGxmValidRegion *,
                            SceGxmSyncObject *, SceGxmSyncObject *, const SceGxmColorSurface *, const SceGxmDepthStencilSurface *);
int __wrap_sceGxmBeginScene(SceGxmContext *c, unsigned int f, const SceGxmRenderTarget *rt, const SceGxmValidRegion *vr,
                            SceGxmSyncObject *vs, SceGxmSyncObject *fs, const SceGxmColorSurface *cs, const SceGxmDepthStencilSurface *ds) {
    int r = __real_sceGxmBeginScene(c, f, rt, vr, vs, fs, cs, ds);
    n_begin++;
    if (r) put("f%d ", frame);
    if (r || is_picked(frame))
        put("BeginScene ctx %p sync %p surface %p data %p = 0x%08x\n", c, fs, cs, cs ? sceGxmColorSurfaceGetData(cs) : NULL, r);
    return r;
}

int __real_sceGxmEndScene(SceGxmContext *, const SceGxmNotification *, const SceGxmNotification *);
int __wrap_sceGxmEndScene(SceGxmContext *c, const SceGxmNotification *v, const SceGxmNotification *f) {
    int r = __real_sceGxmEndScene(c, v, f);
    if (r) put("f%d ", frame);
    if (r || is_picked(frame)) put("EndScene ctx %p = 0x%08x\n", c, r);
    return r;
}

int __real_sceGxmDisplayQueueAddEntry(SceGxmSyncObject *, SceGxmSyncObject *, const void *);
int __wrap_sceGxmDisplayQueueAddEntry(SceGxmSyncObject *o, SceGxmSyncObject *n, const void *d) {
    int r = __real_sceGxmDisplayQueueAddEntry(o, n, d);
    if (r) put("f%d ", frame);
    if (r || is_picked(frame)) put("DisplayQueue old %p new %p addr %p = 0x%08x\n", o, n, *(void *const *)d, r);
    return r;
}

int __real_sceGxmDraw(SceGxmContext *, SceGxmPrimitiveType, SceGxmIndexFormat, const void *, unsigned int);
int __wrap_sceGxmDraw(SceGxmContext *c, SceGxmPrimitiveType p, SceGxmIndexFormat i, const void *d, unsigned int n) {
    int r = __real_sceGxmDraw(c, p, i, d, n);
    n_gxm++;
    if (r) put("f%d ", frame);
    if (r || is_picked(frame)) put("  gxmDraw prim %x count %u = 0x%08x\n", p, n, r);
    return r;
}

void __real_glClear(GLbitfield);
void __wrap_glClear(GLbitfield m) {
    n_clear++;
    LOG("glClear 0x%x\n", m);
    __real_glClear(m);
}

void __real_glClearColor(GLfloat, GLfloat, GLfloat, GLfloat);
void __wrap_glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a) {
    LOG("glClearColor %d %d %d %d /1000\n", (int)(r * 1000), (int)(g * 1000), (int)(b * 1000), (int)(a * 1000));
    __real_glClearColor(r, g, b, a);
}

void __real_glViewport(GLint, GLint, GLsizei, GLsizei);
void __wrap_glViewport(GLint x, GLint y, GLsizei w, GLsizei h) {
    put("f%d glViewport %d %d %d %d\n", frame, x, y, w, h);
    __real_glViewport(x, y, w, h);
}

void __real_glScissor(GLint, GLint, GLsizei, GLsizei);
void __wrap_glScissor(GLint x, GLint y, GLsizei w, GLsizei h) {
    LOG("glScissor %d %d %d %d\n", x, y, w, h);
    __real_glScissor(x, y, w, h);
}

void __real_glEnable(GLenum);
void __wrap_glEnable(GLenum c) { LOG("glEnable 0x%x\n", c); __real_glEnable(c); }
void __real_glDisable(GLenum);
void __wrap_glDisable(GLenum c) { LOG("glDisable 0x%x\n", c); __real_glDisable(c); }
void __real_glColorMask(GLboolean, GLboolean, GLboolean, GLboolean);
void __wrap_glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
    LOG("glColorMask %d %d %d %d\n", r, g, b, a);
    __real_glColorMask(r, g, b, a);
}
void __real_glBlendFunc(GLenum, GLenum);
void __wrap_glBlendFunc(GLenum s, GLenum d) { LOG("glBlendFunc 0x%x 0x%x\n", s, d); __real_glBlendFunc(s, d); }
void __real_glBindFramebuffer(GLenum, GLuint);
void __wrap_glBindFramebuffer(GLenum t, GLuint n) {
    put("f%d glBindFramebuffer 0x%x %u\n", frame, t, n);
    __real_glBindFramebuffer(t, n);
}

void __real_glUseProgram(GLuint);
void __wrap_glUseProgram(GLuint p) { LOG("glUseProgram %u\n", p); __real_glUseProgram(p); }
void __real_glBindTexture(GLenum, GLuint);
void __wrap_glBindTexture(GLenum t, GLuint n) { LOG("glBindTexture 0x%x %u\n", t, n); __real_glBindTexture(t, n); }

void __real_glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
void __wrap_glTexImage2D(GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void *d) {
    put("f%d glTexImage2D level %d internal 0x%x %dx%d format 0x%x type 0x%x data %p\n", frame, l, i, w, h, f, ty, d);
    __real_glTexImage2D(t, l, i, w, h, b, f, ty, d);
}

void __real_glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
void __wrap_glVertexAttribPointer(GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void *p) {
    if (i < 16) attr[i] = p;
    LOG("  attrib %u: size %d type 0x%x norm %d stride %d ptr %p\n", i, s, t, n, st, p);
    __real_glVertexAttribPointer(i, s, t, n, st, p);
}

void __real_glDrawElements(GLenum, GLsizei, GLenum, const void *);
void __wrap_glDrawElements(GLenum m, GLsizei c, GLenum t, const void *p) {
    n_elements++;
    if (is_picked(frame)) {
        GLint prog = -1, tex = -1;
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
        put("glDrawElements mode 0x%x count %d type 0x%x prog %d tex %d", m, c, t, prog, tex);
        if (attr[0]) {
            const float *v = attr[0];
            put(" vertex0 %d %d %d", (int)v[0], (int)v[1], (int)v[2]);
        }
        put("\n");
    }
    __real_glDrawElements(m, c, t, p);
}

void __real_glDrawArrays(GLenum, GLint, GLsizei);
void __wrap_glDrawArrays(GLenum m, GLint f, GLsizei c) {
    n_arrays++;
    LOG("glDrawArrays mode 0x%x first %d count %d\n", m, f, c);
    __real_glDrawArrays(m, f, c);
}

static void put_floats(const char *name, GLint loc, const GLfloat *v, int n) {
    if (!is_picked(frame)) return;
    put("  %s %d:", name, loc);
    for (int i = 0; i < n; i++) put(" %d", (int)(v[i] * 10000));
    put(" /10000\n");
}

void __real_glUniform1i(GLint, GLint);
void __wrap_glUniform1i(GLint l, GLint v) { LOG("  uniform1i %d: %d\n", l, v); __real_glUniform1i(l, v); }
void __real_glUniform1f(GLint, GLfloat);
void __wrap_glUniform1f(GLint l, GLfloat v) { put_floats("uniform1f", l, &v, 1); __real_glUniform1f(l, v); }
void __real_glUniform2fv(GLint, GLsizei, const GLfloat *);
void __wrap_glUniform2fv(GLint l, GLsizei c, const GLfloat *v) { put_floats("uniform2fv", l, v, 2 * c); __real_glUniform2fv(l, c, v); }
void __real_glUniform1fv(GLint, GLsizei, const GLfloat *);
void __wrap_glUniform1fv(GLint l, GLsizei c, const GLfloat *v) { put_floats("uniform1fv", l, v, c); __real_glUniform1fv(l, c, v); }
void __real_glUniform1iv(GLint, GLsizei, const GLint *);
void __wrap_glUniform1iv(GLint l, GLsizei c, const GLint *v) { LOG("  uniform1iv %d: %d (n %d)\n", l, v[0], c); __real_glUniform1iv(l, c, v); }
void __real_glUniform4fv(GLint, GLsizei, const GLfloat *);
void __wrap_glUniform4fv(GLint l, GLsizei c, const GLfloat *v) { put_floats("uniform4fv", l, v, 4 * c); __real_glUniform4fv(l, c, v); }
void __real_glUniformMatrix4fv(GLint, GLsizei, GLboolean, const GLfloat *);
void __wrap_glUniformMatrix4fv(GLint l, GLsizei c, GLboolean t, const GLfloat *v) {
    put_floats("matrix4", l, v, 16);
    __real_glUniformMatrix4fv(l, c, t, v);
}
