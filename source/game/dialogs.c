/*
 * Vita versions of the Android alert dialogs. Message numbers and the events
 * sent back are the ones used by SharedActivity$13 in the APK.
 */
#include "game/game.h"
#include "utils/logger.h"

#include <psp2/ctrl.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/message_dialog.h>
#include <vitaGL.h>
#include <stdio.h>
#include <string.h>

#define QUEUE_LEN 4

typedef struct { int msg; bool exit_after; char text[256]; } Request;

static Request queue[QUEUE_LEN];
static int queued;
static bool exit_requested;

static void push(int msg, const char *text, bool exit_after) {
    if (queued == QUEUE_LEN) {
        l_error("dialogs: queue full, dropping %d", msg);
        if (exit_after) exit_requested = true;
        return;
    }
    Request *r = &queue[queued++];
    r->msg = msg;
    r->exit_after = exit_after;
    snprintf(r->text, sizeof(r->text), "%s", text ? text : "");
}

void dialogs_request_alert(int msg)                               { push(msg, NULL, false); }
void dialogs_request_message(const char *text, bool exit_after)   { push(-1, text, exit_after); }
void dialogs_request_exit(void)                                   { exit_requested = true; }

static bool show(const char *text, bool yes_no) {
    SceMsgDialogUserMessageParam user;
    sceClibMemset(&user, 0, sizeof(user));
    user.buttonType = yes_no ? SCE_MSG_DIALOG_BUTTON_TYPE_YESNO : SCE_MSG_DIALOG_BUTTON_TYPE_OK;
    user.msg = (const SceChar8 *)text;

    SceMsgDialogParam param;
    sceMsgDialogParamInit(&param);
    _sceCommonDialogSetMagicNumber(&param.commonParam);
    param.mode = SCE_MSG_DIALOG_MODE_USER_MSG;
    param.userMsgParam = &user;

    int err = sceMsgDialogInit(&param);
    if (err < 0) {
        l_error("dialogs: sceMsgDialogInit: 0x%08x", err);
        return false;
    }
    // The dialog is blended over the frame, so start each one from black.
    // The game sets its own clear color every frame.
    glClearColor(0, 0, 0, 1);
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        glClear(GL_COLOR_BUFFER_BIT);
        vglSwapBuffers(GL_TRUE);
    }

    SceMsgDialogResult result;
    sceClibMemset(&result, 0, sizeof(result));
    sceMsgDialogGetResult(&result);
    sceMsgDialogTerm();
    // The analog sticks may stop working after a system dialog
    sceCtrlSetSamplingModeExt(SCE_CTRL_MODE_ANALOG_WIDE);
    return result.buttonId == SCE_MSG_DIALOG_BUTTON_ID_YES;
}

#define GOLD_WARNING "Your current gold will also be erased.\nAre you sure you wish to continue?"

static void run_alert(int msg, void (*send)(int)) {
    switch (msg) {
        case 0:  show("Not enough Gold", false); break;
        case 1:  show("To enter the survival mode,\n50 stages of scenario mode must be cleared.", false); break;
        case 2:  show("Successfully Saved", false); break;
        case 3:  show("Full upgraded", false); break;
        case 4:  show("At least one weapon must be selected", false); break;
        case 5:  show("Minimum of LV1 can select", false); break;
        case 6:  show("All slot full", false); break;
        case 7:  if (show("Are you sure you want to quit?", true)) send(7); break;
        case 8:
            if (show("If you start a new game, you will overwrite your current saved game.\n"
                     "Start a new game?", true) && show(GOLD_WARNING, true)) send(8);
            break;
        case 9:
            if (show("The previously saved data will be deleted when you change the difficulty.\n"
                     "Change the difficulty?", true) && show(GOLD_WARNING, true)) send(9);
            break;
        case 10: show("Data initialized.", false); break;
        case 11: send(show("Unfinished game detected.\nWould you like to load and continue it?", true) ? 11 : 12); break;
        case 13: send(13); break; // Android skips the ranking prompt too
        case 15:
        case 30: if (show("Are you sure you want to quit?", true)) exit_requested = true; break;
        case 16: show("Memory Error", false); exit_requested = true; break;
        case 20:
        case 21: show("Online save transfer is not available on the Vita.", false); break;
        case 24: show("Restoration failed!", false); break;
        case 25: send(41); break; // "rate this app": answer "no"
        case 26:
        case 28: show("Gifts can be received only after clearing the first stage.", false); break;
        case 27: show("Not enough Gold", false); break;
        default: l_error("dialogs: unknown alert %d", msg); break;
    }
}

void dialogs_run(void (*send)(int)) {
    // Answers may queue further requests, so work on a copy.
    Request work[QUEUE_LEN];
    int n = queued;
    memcpy(work, queue, sizeof(work));
    queued = 0;

    for (int i = 0; i < n; i++) {
        if (work[i].msg >= 0) {
            run_alert(work[i].msg, send);
        } else {
            show(work[i].text, false);
            if (work[i].exit_after) exit_requested = true;
        }
    }
    if (exit_requested) sceKernelExitProcess(0);
}
