/* Glue between the game library, the fake Java side and the Vita. */
#ifndef GAME_H
#define GAME_H

#include <stdbool.h>

#define APK_PATH  DATA_PATH "game.apk"
#define SAVE_PATH DATA_PATH "saves/"

// java.c
void java_init(void);

// dialogs.c: requests are queued by the game and shown between frames.
void dialogs_request_alert(int msg);
void dialogs_request_message(const char *text, bool exit_after);
void dialogs_request_exit(void);
void dialogs_run(void (*send_event)(int event));

#endif
