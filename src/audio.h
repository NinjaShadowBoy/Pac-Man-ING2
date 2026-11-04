#ifndef PACMAN_AUDIO_H
#define PACMAN_AUDIO_H

#include <stdbool.h>

// Every sound plays on its own mixer channel, numbered like the sound.
typedef enum {
    SOUND_TRACK_0, // Stage music, one per level modulo NUM_LEVEL_TRACKS
    SOUND_TRACK_1,
    SOUND_TRACK_2,
    SOUND_TRACK_3,
    SOUND_TRACK_4,
    SOUND_TRACK_5,
    SOUND_TRACK_6,
    SOUND_STAGE_CLEAR,
    SOUND_BACKGROUND,
    SOUND_EAT,
    SOUND_SPECIAL_FOOD,
    SOUND_HURT,
    SOUND_GHOST_EATEN,
    SOUND_DIE,
    SOUND_CLICK,
    SOUND_MAIN_MENU,
    SOUND_STAGE_SELECT,
    SOUND_LEADERBOARDS,
    SOUND_ALARM,
    SOUND_NAME_ENTRY,
    SOUND_BEGIN,
    SOUND_COIN,
    SOUND_TYPE,
    SOUND_FAIL_LEVEL,
    SOUND_COUNT
} Sound;

#define NUM_LEVEL_TRACKS 7

// Open the audio device and load the sounds. On failure the game runs
// silently: every other function becomes a no-op.
bool audio_init(void);
void audio_quit(void);

void audio_play(Sound sound, int loops); // loops: -1 forever
void audio_fade_in(Sound sound, int loops, int ms);
void audio_fade_out(Sound sound, int ms);
void audio_halt(Sound sound);
bool audio_is_playing(Sound sound);

#endif
