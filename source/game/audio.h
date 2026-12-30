/* Replacement for the game's Java sound classes (GunnerSound / NexusSound). */
#ifndef GAME_AUDIO_H
#define GAME_AUDIO_H

void audio_init(void);
void audio_play(int id, int loop); // 0..46: effects, 900..902: music
void audio_stop_bgm(void);
void audio_stop_all(void);

#endif
