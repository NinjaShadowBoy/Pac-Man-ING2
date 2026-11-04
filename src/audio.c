#include "audio.h"

#include <SDL.h>
#include <SDL_mixer.h>

#include "resources.h"

#define DEFAULT_VOLUME (-1)

typedef struct {
    const char *file; // NULL: shares the chunk of another sound, see chunk_of()
    int volume;       // 0..MIX_MAX_VOLUME, or DEFAULT_VOLUME
} SoundFile;

static const SoundFile SOUND_FILES[SOUND_COUNT] = {
    [SOUND_TRACK_0] = {"sounds/lvl7.mp3", 30},
    [SOUND_TRACK_1] = {"sounds/lvl1.mp3", 30},
    [SOUND_TRACK_2] = {"sounds/lvl2.mp3", 30},
    [SOUND_TRACK_3] = {"sounds/lvl3.mp3", 30},
    [SOUND_TRACK_4] = {"sounds/lvl4.mp3", 30},
    [SOUND_TRACK_5] = {"sounds/lvl5.mp3", 30},
    [SOUND_TRACK_6] = {"sounds/lvl6.mp3", 30},
    [SOUND_STAGE_CLEAR] = {"sounds/Stage Clear.mp3", 70},
    [SOUND_BACKGROUND] = {"sounds/Background 1.mp3", 50},
    [SOUND_EAT] = {"sounds/Chomp High2.mp3", 25},
    [SOUND_SPECIAL_FOOD] = {"sounds/The super saiyan aura Sound and video.mp3", 120},
    [SOUND_HURT] = {"sounds/Jump117.wav", 50},
    [SOUND_GHOST_EATEN] = {"sounds/creature-cry-of-hurt.wav", 70},
    [SOUND_DIE] = {"sounds/Death.mp3", 80},
    [SOUND_CLICK] = {NULL, DEFAULT_VOLUME},
    [SOUND_MAIN_MENU] = {"sounds/Nicky_Larson.mp3", 80},
    [SOUND_STAGE_SELECT] = {"sounds/Stage Select.mp3", 30},
    [SOUND_LEADERBOARDS] = {"sounds/LeaderBoards.mp3", DEFAULT_VOLUME},
    [SOUND_ALARM] = {"sounds/Alarm.mp3", 120},
    [SOUND_NAME_ENTRY] = {"sounds/Name Entry (1st).mp3", DEFAULT_VOLUME},
    [SOUND_BEGIN] = {"sounds/Start.mp3", 100},
    [SOUND_COIN] = {"sounds/coin.mp3", DEFAULT_VOLUME},
    [SOUND_TYPE] = {"sounds/type.mp3", 120},
    [SOUND_FAIL_LEVEL] = {"sounds/mixkit-player-losing-or-failing-2042.wav", DEFAULT_VOLUME},
};

static bool audioReady = false;
static Mix_Chunk *chunks[SOUND_COUNT]; // Owned chunks, one per sound with a file

static bool valid(Sound sound) {
    return audioReady && sound >= 0 && sound < SOUND_COUNT;
}

static Mix_Chunk *chunk_of(Sound sound) {
    // The menu click reuses the chomp sound
    return sound == SOUND_CLICK ? chunks[SOUND_EAT] : chunks[sound];
}

bool audio_init(void) {
    if ((Mix_Init(MIX_INIT_MP3) & MIX_INIT_MP3) == 0) {
        SDL_Log("MP3 support unavailable: %s", Mix_GetError());
    }
    if (Mix_OpenAudio(MIX_DEFAULT_FREQUENCY, MIX_DEFAULT_FORMAT, MIX_DEFAULT_CHANNELS, 1024) != 0) {
        SDL_Log("Audio disabled, cannot open device: %s", Mix_GetError());
        Mix_Quit();
        return false;
    }
    Mix_AllocateChannels(SOUND_COUNT);
    for (int s = 0; s < SOUND_COUNT; s++) {
        if (SOUND_FILES[s].file == NULL) {
            continue;
        }
        SDL_RWops *file = resource_open(SOUND_FILES[s].file);
        chunks[s] = file != NULL ? Mix_LoadWAV_RW(file, 1) : NULL;
        if (chunks[s] == NULL) {
            SDL_Log("Cannot load sound %s: %s", SOUND_FILES[s].file, Mix_GetError());
            continue;
        }
        if (SOUND_FILES[s].volume != DEFAULT_VOLUME) {
            Mix_VolumeChunk(chunks[s], SOUND_FILES[s].volume);
        }
    }
    audioReady = true;
    return true;
}

void audio_quit(void) {
    if (!audioReady) {
        return;
    }
    Mix_HaltChannel(-1);
    for (int s = 0; s < SOUND_COUNT; s++) {
        if (chunks[s] != NULL) {
            Mix_FreeChunk(chunks[s]);
            chunks[s] = NULL;
        }
    }
    Mix_CloseAudio();
    Mix_Quit();
    audioReady = false;
}

void audio_play(Sound sound, int loops) {
    if (valid(sound) && chunk_of(sound) != NULL) {
        Mix_PlayChannel(sound, chunk_of(sound), loops);
    }
}

void audio_fade_in(Sound sound, int loops, int ms) {
    if (valid(sound) && chunk_of(sound) != NULL) {
        Mix_FadeInChannel(sound, chunk_of(sound), loops, ms);
    }
}

void audio_fade_out(Sound sound, int ms) {
    if (valid(sound)) {
        Mix_FadeOutChannel(sound, ms);
    }
}

void audio_halt(Sound sound) {
    if (valid(sound)) {
        Mix_HaltChannel(sound);
    }
}

bool audio_is_playing(Sound sound) {
    return valid(sound) && Mix_Playing(sound) != 0;
}
