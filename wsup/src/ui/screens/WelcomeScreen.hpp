#pragma once
# include "../Screen.hpp"
#include "../widgets/PillButton.hpp"

class WelcomeScreen : public Screen {
public:
    void handleEvent(const SDL_Event& event, AppState& state) override;
    void render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) override;

private:
    PillButton btnContinue{ "A", "CONTINUE",        { 36, 165, 105, 255 } };
    PillButton btnSkip    { "X", "DON'T SHOW AGAIN", { 195, 130, 42, 255 } };
    PillButton btnCredits { "Y", "CREDITS",          { 0, 165, 225, 255 } };
    bool showCredits = false;
};