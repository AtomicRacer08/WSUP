#include <SDL2/SDL.h>
#include <cstdio>
#include <vector>

#include "AppState.hpp"
#include "ui/DualDisplay.hpp"
#include "ui/Screen.hpp"
#include "ui/screens/WelcomeScreen.hpp"
#include "ui/screens/GoodbyeScreen.hpp"
#include "ui/TextRenderer.hpp"
#include "ui/screens/SaveSelectScreen.hpp"


void handleInput(AppState& state, Screen& activeScreen, std::vector<SDL_GameController*>& pads) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            state.running = false;
        }
        else if (event.type == SDL_CONTROLLERDEVICEADDED) {
            if (SDL_IsGameController(event.cdevice.which)) {
                SDL_GameController* c = SDL_GameControllerOpen(event.cdevice.which);
                if (c != nullptr) pads.push_back(c);
            }
        }
        else if (event.type == SDL_CONTROLLERBUTTONDOWN &&
                 event.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
            state.nextScreen = ScreenId::Goodbye;
        }
        else if (event.type == SDL_JOYBUTTONDOWN &&
                 (event.jbutton.button == 9 || event.jbutton.button == 10)) {
            state.nextScreen = ScreenId::Goodbye;
        }
        else {
            activeScreen.handleEvent(event, state);
        }
    }
}

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK);

    std::vector<SDL_GameController*> pads;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            SDL_GameController* c = SDL_GameControllerOpen(i);
            if (c != nullptr) pads.push_back(c);
        }
    }

    DualDisplay display;
    if (!display.init()) {
        SDL_Quit();
        return 1;
    }


    TextRenderer text;
    text.init("romfs:/ThaleahFat.ttf");


    AppState state;
    FILE* skipFile = std::fopen("fs:/vol/external01/wiiu/apps/wsup/.skip_welcome", "r");
    if (skipFile != nullptr) {
        std::fclose(skipFile);
        state.currentScreen = ScreenId::SaveSelect;
        state.nextScreen = ScreenId::SaveSelect;
    }

    WelcomeScreen welcomeScreen;
    SaveSelectScreen saveSelectScreen;
    GoodbyeScreen goodbyeScreen;

    auto getScreen = [&](ScreenId id) -> Screen* {
        switch (id) {
            case ScreenId::Welcome:
                return &welcomeScreen;
            case ScreenId::SaveSelect:
                return &saveSelectScreen;
            case ScreenId::Storage:
            case ScreenId::Goodbye:
            default:
                return &goodbyeScreen;
        }
    };

    Screen* activeScreen = getScreen(state.currentScreen);

    while (state.running) {
        handleInput(state, *activeScreen, pads);
        activeScreen->update(state);
        activeScreen->render(display.renderer(), text, state);
        display.present();

        if (state.nextScreen != state.currentScreen) {
            state.currentScreen = state.nextScreen;
            activeScreen = getScreen(state.currentScreen);
        }
    }

    for (SDL_GameController* c : pads) {
        SDL_GameControllerClose(c);
    }
    text.destroy();
    display.destroy();
    SDL_Quit();
    return 0;
}
