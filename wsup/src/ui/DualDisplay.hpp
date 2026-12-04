#pragma once
#include <SDL2/SDL.h>

class DualDisplay {
public:
    bool init();
    void destroy();

    SDL_Renderer* renderer() const { return m_renderer; }
    void present();

private:
    SDL_Window*   m_window   = nullptr;
    SDL_Renderer* m_renderer = nullptr;
};
