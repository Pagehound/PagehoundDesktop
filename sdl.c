// Keep SDL's platform-specific audio spec and subsystem lifetime at the ABI boundary.
#define SDL_MAIN_HANDLED
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif

static SDL_AudioDeviceID open_device(int rate, int dummy) {
    SDL_SetMainReady();
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    const char *driver = SDL_GetCurrentAudioDriver();
    if (dummy && (!driver || SDL_strcmp(driver, "dummy") != 0)) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return 0;
    }
    SDL_AudioSpec spec = {
        .freq = rate, .format = AUDIO_S16LSB, .channels = 1, .samples = 512
    };
    SDL_AudioDeviceID id = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (!id) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return id;
}

SDL_AudioDeviceID ph_audio_open(int rate) {
    return open_device(rate, 0);
}

void ph_audio_close(SDL_AudioDeviceID id) {
    if (!id) return;
    SDL_CloseAudioDevice(id);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

// In a test process, force the silent backend even if a real device is present.
SDL_AudioDeviceID ph_audio_dummy(int rate) {
    if (!SDL_SetHintWithPriority("SDL_AUDIODRIVER", "dummy", SDL_HINT_OVERRIDE)) return 0;
    return open_device(rate, 1);
}

// The destination is fixed. Never pass book or account data to the browser.
int ph_open_policy(void) {
    return SDL_OpenURL("https://github.com/Pagehound/PagehoundDesktop/blob/main/PRIVACY.md");
}
