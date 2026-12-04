#pragma once
# include "../Screen.hpp"

class GoodbyeScreen : public Screen {
public:
    void update(AppState& state) override;
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) override;

private:
    int framesLeft = 60;
};