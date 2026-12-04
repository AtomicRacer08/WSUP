#include "GoodbyeScreen.hpp"

void GoodbyeScreen::update(AppState& state) {
    Screen::update(state);

    framesLeft--;
    if (framesLeft <= 0) {
        state.running = false;
    }
}

void GoodbyeScreen::render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) {
    (void)state;

    SDL_SetRenderDrawColor(renderer, 18, 22, 36, 255);
    SDL_RenderClear(renderer);

    SDL_Rect card = { 390, 270, 500, 180 };
    SDL_SetRenderDrawColor(renderer, 32, 42, 68, 255);
    SDL_RenderFillRect(renderer, &card);

    SDL_SetRenderDrawColor(renderer, 0, 195, 255, 255);
    SDL_RenderDrawRect(renderer, &card);

    text.drawCentered(renderer, "GOODBYE!", 640, 310, { 0, 210, 255, 255 }, 48);
    text.drawCentered(renderer, "See you next time, Trainer!", 640, 375, { 240, 244, 252, 255 }, 32);
}