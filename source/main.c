#include "utils/init.h"
#include "utils/glutil.h"
#include "utils/logger.h"
#include "utils/dialog.h"
#include "utils/utils.h"
#include "game/audio.h"
#include "game/game.h"
#include "reimpl/controls.h"

#include <math.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include <falso_jni/FalsoJNI.h>
#include <so_util/so_util.h>

int _newlib_heap_size_user = 256 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 2 * 1024 * 1024;

#ifdef USE_SCELIBC_IO
int sceLibcHeapSize = 4 * 1024 * 1024;
#endif

so_module so_mod;

#define SCREEN_W 960
#define SCREEN_H 544
#define FRAME_US 50000 // the Java renderer limits the game to 20 updates/s

#define JNI_FN(name) "Java_com_gamevil_cartoonwars_gunner_JNINatives_" name
#define CLAZZ ((jclass)0x42424242)

static void (*nativeInit)(JNIEnv *, jclass, int w, int h, jstring apk);
static void (*nativeResize)(JNIEnv *, jclass, int w, int h);
static void (*nativeUpdate)(JNIEnv *, jclass);
static void (*nativeOnTouch)(JNIEnv *, jclass, int action, float x, float y, int id);
static void (*nativeOnEvent)(JNIEnv *, jclass, int event);

static void *symbol(const char *name) {
    void *p = (void *)so_symbol(&so_mod, name);
    if (!p) fatal_error("Error: %s not found in the game library.", name);
    return p;
}

static void send_event(int event) { nativeOnEvent(&jni, CLAZZ, event); }

/* ---- Input ------------------------------------------------------------- */

enum { TOUCH_DOWN = 0, TOUCH_UP = 1, TOUCH_MOVE = 2 }; // MotionEvent actions
#define EVENT_BACK 14

// bzStateGame::m_nState; 3 is the battle screen.
#define STATE_OFFSET 0xb148
#define STATE_BATTLE 3
static void **state_game;

static int game_state(void) {
    return *state_game ? *(int *)((char *)*state_game + STATE_OFFSET) : -1;
}

// On-screen buttons of the battle screen, in the game's 480x320 layout
// (bzStateGame::setKey). Physical buttons act as fingers placed on them.
typedef struct { float x, y; bool want, held; } VirtualKey;
enum { VK_STICK, VK_FIRE_LEFT, VK_FIRE_RIGHT, VK_WEAPON, VK_SKILL_1, VK_SKILL_2, VK_PAUSE, VK_COUNT };

#define STICK_X 88.f
#define STICK_Y 268.f
#define STICK_RADIUS 50.f
static VirtualKey vkeys[VK_COUNT] = {
    [VK_STICK]      = { STICK_X, STICK_Y },
    [VK_FIRE_LEFT]  = { 372, 275 },
    [VK_FIRE_RIGHT] = { 442, 277 },
    [VK_WEAPON]     = { 292, 271 },
    [VK_SKILL_1]    = { 372, 214 },
    [VK_SKILL_2]    = { 433, 214 },
    [VK_PAUSE]      = { 456, 22 },
};

static bool dpad_up, dpad_down, dpad_left, dpad_right, jump, fire_l, fire_r;
static float lx, ly, rx;

static void touch(int action, float x, float y, int id) {
    nativeOnTouch(&jni, CLAZZ, action, x, y, id);
}

static void vkey_send(int i, int action) {
    touch(action, vkeys[i].x * SCREEN_W / 480.f, vkeys[i].y * SCREEN_H / 320.f, 10 + i);
}

static void update_virtual_keys(void) {
    float dx = dpad_left ? -1.f : dpad_right ? 1.f : lx;
    float dy = (dpad_up || jump) ? -1.f : dpad_down ? 1.f : ly;

    // The game only uses the direction, in whole pixels, so always push the
    // on-screen stick all the way to keep small tilts accurate.
    float tilt = sqrtf(dx * dx + dy * dy);
    vkeys[VK_STICK].want = tilt > 0.f;
    if (vkeys[VK_STICK].want) {
        vkeys[VK_STICK].x = STICK_X + dx / tilt * STICK_RADIUS;
        vkeys[VK_STICK].y = STICK_Y + dy / tilt * STICK_RADIUS;
    }
    vkeys[VK_FIRE_LEFT].want  = fire_l || rx < -0.4f;
    vkeys[VK_FIRE_RIGHT].want = !vkeys[VK_FIRE_LEFT].want && (fire_r || rx > 0.4f);

    // Menus reuse the same coordinates for other buttons, so leave them alone.
    // Keys still held at that point are released once the battle resumes.
    if (game_state() != STATE_BATTLE) return;

    // Releases first: letting go of one fire button must not cancel the other.
    for (int i = 0; i < VK_COUNT; i++) {
        if (vkeys[i].held && !vkeys[i].want) {
            vkeys[i].held = false;
            vkey_send(i, TOUCH_UP);
        }
    }
    for (int i = 0; i < VK_COUNT; i++) {
        if (!vkeys[i].want) continue;
        bool was_held = vkeys[i].held;
        vkeys[i].held = true;
        if (!was_held) vkey_send(i, TOUCH_DOWN);
        else if (i <= VK_FIRE_RIGHT) vkey_send(i, TOUCH_MOVE);
        if (game_state() != STATE_BATTLE) return;
    }
}

void controls_handler_key(int32_t keycode, ControlsAction action) {
    bool down = action == CONTROLS_ACTION_DOWN;
    switch (keycode) {
        case AKEYCODE_DPAD_UP:       dpad_up = down; break;
        case AKEYCODE_DPAD_DOWN:     dpad_down = down; break;
        case AKEYCODE_DPAD_LEFT:     dpad_left = down; break;
        case AKEYCODE_DPAD_RIGHT:    dpad_right = down; break;
        case AKEYCODE_BUTTON_A:      jump = down; break;
        case AKEYCODE_BUTTON_X:      fire_l = down; break;
        case AKEYCODE_BUTTON_B:
            fire_r = down;
            if (down && game_state() != STATE_BATTLE) send_event(EVENT_BACK);
            break;
        case AKEYCODE_BUTTON_Y:      vkeys[VK_WEAPON].want = down; break;
        case AKEYCODE_BUTTON_L1:     vkeys[VK_SKILL_1].want = down; break;
        case AKEYCODE_BUTTON_R1:     vkeys[VK_SKILL_2].want = down; break;
        case AKEYCODE_BUTTON_START:  vkeys[VK_PAUSE].want = down; break;
        case AKEYCODE_BUTTON_SELECT: if (down) send_event(EVENT_BACK); break;
    }
}

void controls_handler_touch(int32_t id, float x, float y, ControlsAction action) {
    touch(action == CONTROLS_ACTION_DOWN ? TOUCH_DOWN :
          action == CONTROLS_ACTION_UP   ? TOUCH_UP : TOUCH_MOVE, x, y, id);
}

void controls_handler_analog(ControlsStickId which, float x, float y, ControlsAction action) {
    if (which == CONTROLS_STICK_LEFT) {
        lx = x;
        ly = y;
    } else {
        rx = x;
    }
}

/* ------------------------------------------------------------------------ */

int main() {
    soloader_init_all();

    if (!file_exists(APK_PATH))
        fatal_error("Missing data file:\n%s", APK_PATH);
    sceIoMkdir(DATA_PATH "saves", 0777);

    int (*JNI_OnLoad)(void *jvm) = symbol("JNI_OnLoad");
    void (*InitializeJNIGlobalRef)(JNIEnv *, jclass) = symbol(JNI_FN("InitializeJNIGlobalRef"));
    void (*nativeLoadAssetMgr)(JNIEnv *, jclass, jobject) = symbol(JNI_FN("nativeLoadAssetMgr"));
    nativeInit    = symbol(JNI_FN("nativeInit__IILjava_lang_String_2"));
    nativeResize  = symbol(JNI_FN("nativeResize"));
    nativeUpdate  = symbol(JNI_FN("nativeUpdate"));
    nativeOnTouch = symbol(JNI_FN("nativeOnTouch"));
    nativeOnEvent = symbol(JNI_FN("nativeOnEvent"));
    state_game    = symbol("_ZN11bzStateGame11m_pInstanceE");

    java_init();
    JNI_OnLoad(&jvm);
    InitializeJNIGlobalRef(&jni, CLAZZ);

    gl_init();
    audio_init();

    nativeLoadAssetMgr(&jni, CLAZZ, CLAZZ);
    nativeInit(&jni, CLAZZ, SCREEN_W, SCREEN_H, jni->NewStringUTF(&jni, APK_PATH));
    nativeResize(&jni, CLAZZ, SCREEN_W, SCREEN_H);
    l_success("Game initialized.");

    SceUInt64 last = sceKernelGetProcessTimeWide();
    while (1) {
        controls_poll();
        update_virtual_keys();
        nativeUpdate(&jni, CLAZZ);
        gl_swap();
        dialogs_run(send_event);

        SceUInt64 elapsed = sceKernelGetProcessTimeWide() - last;
        if (elapsed < FRAME_US) sceKernelDelayThread(FRAME_US - elapsed);
        last = sceKernelGetProcessTimeWide();
    }
}
