#include "WelcomeScreen.hpp"
#include <cstdio>
#include <sys/stat.h>

namespace {
    void saveSkipFlag() {
        mkdir("fs:/vol/external01/wiiu", 0777);
        mkdir("fs:/vol/external01/wiiu/apps", 0777);
        mkdir("fs:/vol/external01/wiiu/apps/wsup", 0777);

        FILE* flag = std::fopen("fs:/vol/external01/wiiu/apps/wsup/.skip_welcome", "w");
        if (flag != nullptr) {
            std::fputs("1", flag);
            std::fclose(flag);
        }
    }

    bool pointInRect(int x, int y, const SDL_Rect& r) {
        return x >= r.x && x <= (r.x + r.w) && y >= r.y && y <= (r.y + r.h);
    }
}

void WelcomeScreen::handleEvent(const SDL_Event& event, AppState& state) {
    const SDL_Rect btnContinue = { 180, 540, 300, 64 };
    const SDL_Rect btnSkip     = { 490, 540, 300, 64 };
    const SDL_Rect btnCredits  = { 800, 540, 300, 64 };

    if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        if (event.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
            state.nextScreen = ScreenId::SaveSelect;
        }
        else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_X) {
            saveSkipFlag();
            state.nextScreen = ScreenId::SaveSelect;
        }
        else if (event.cbutton.button == SDL_CONTROLLER_BUTTON_Y) {
            showCredits = !showCredits;
        }
    }
    else if (event.type == SDL_FINGERDOWN) {
        int tx = static_cast<int>(event.tfinger.x * 1280.0f);
        int ty = static_cast<int>(event.tfinger.y * 720.0f);

        if (pointInRect(tx, ty, btnContinue)) {
            state.nextScreen = ScreenId::SaveSelect;
        }
        else if (pointInRect(tx, ty, btnSkip)) {
            saveSkipFlag();
            state.nextScreen = ScreenId::SaveSelect;
        }
        else if (pointInRect(tx, ty, btnCredits)) {
            showCredits = !showCredits;
        }
    }
}

void WelcomeScreen::render(SDL_Renderer* renderer, const TextRenderer& text, const AppState& state) {
    (void)state;

    const SDL_Color white  = { 240, 244, 252, 255 };
    const SDL_Color cyan   = { 0, 210, 255, 255 };
    const SDL_Color silver = { 185, 198, 220, 255 };
    const SDL_Color gold   = { 255, 210, 90, 255 };

    SDL_SetRenderDrawColor(renderer, 18, 24, 38, 255);
    SDL_RenderClear(renderer);

    SDL_Rect panel = { 180, 90, 920, 410 };
    SDL_SetRenderDrawColor(renderer, showCredits ? 34 : 28, showCredits ? 28 : 36, 56, 255);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 0, 195, 255, 255);
    SDL_RenderDrawRect(renderer, &panel);

    text.drawCentered(renderer, "WSUP - WII SAVE U POKEMON", 640, 115, cyan, 48);

    if (!showCredits) {
        text.drawCentered(renderer, "DISCLAIMER & SAFETY NOTICE", 640, 185, gold, 32);
        text.drawCentered(renderer, "Always keep backups of your save files before editing.", 640, 240, white, 32);
        text.drawCentered(renderer, "WSUP creates automatic backups before every save.", 640, 285, silver, 32);
        text.drawCentered(renderer, "Use Expert or Force mode at your own risk.", 640, 330, silver, 32);
        text.drawCentered(renderer, "Press [+] at any time to exit safely.", 640, 410, cyan, 32);
    } else {
        text.drawCentered(renderer, "CREDITS & OPEN SOURCE", 640, 185, gold, 32);
        text.drawCentered(renderer, "PKSM-Core - FlagBrew (Save & Pokemon Engine)", 640, 245, white, 32);
        text.drawCentered(renderer, "ThaleahFat Font - Rick Hoppmann / Tiny Worlds (CC BY 4.0)", 640, 295, white, 32);
        text.drawCentered(renderer, "Built with devkitPro, wut & SDL2 for Wii U", 640, 345, silver, 32);
    }

    SDL_Rect btnContinue = { 180, 540, 300, 64 };
    SDL_Rect btnSkip     = { 490, 540, 300, 64 };
    SDL_Rect btnCredits  = { 800, 540, 300, 64 };

    SDL_SetRenderDrawColor(renderer, 36, 140, 88, 255);
    SDL_RenderFillRect(renderer, &btnContinue);
    text.drawCentered(renderer, "[A] CONTINUE", 330, 556, white, 32);

    SDL_SetRenderDrawColor(renderer, 175, 115, 36, 255);
    SDL_RenderFillRect(renderer, &btnSkip);
    text.drawCentered(renderer, "[X] DON'T SHOW AGAIN", 640, 556, white, 32);

    SDL_SetRenderDrawColor(renderer, 36, 120, 185, 255);
    SDL_RenderFillRect(renderer, &btnCredits);
    text.drawCentered(renderer, showCredits ? "[Y] DISCLAIMER" : "[Y] CREDITS", 950, 556, white, 32);
}
