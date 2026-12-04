#pragma once
#include <SDL2\SDL.h>
#include "../AppState.hpp"
#include "TextRenderer.hpp"

class Screen {
    public:
        virtual ~Screen() =default;

        virtual void handleEvent(const SDL_Event& event, AppState& state) {}
        virtual void update(AppState& state){
            if (state.toastFrames > 0) {
                state.toastFrames--;
            }
        }

        virtual void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) = 0;
};