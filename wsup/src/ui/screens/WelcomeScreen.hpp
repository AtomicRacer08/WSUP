#pragma once
# include "../Screen.hpp"

class WelcomeScreen : public Screen {
public:
    void handleEvent(const SDL_Event& event, AppState& state) override;
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) override;

private:
    bool showCredits = false;
};