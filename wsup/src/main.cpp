#include <SDL2/SDL.h>
#include <cstdio>
#include <vector>
#include <curl/curl.h>
#include <sysapp/launch.h>

#include "AppState.hpp"
#include "ui/DualDisplay.hpp"
#include "ui/Screen.hpp"
#include "ui/screens/WelcomeScreen.hpp"
#include "ui/screens/GoodbyeScreen.hpp"
#include "ui/TextRenderer.hpp"
#include "ui/screens/SaveSelectScreen.hpp"
#include <mocha/mocha.h>
#include "ui/screens/StorageScreen.hpp"
#include "ui/components/SettingsDrawer.hpp"
#include "SettingsManager.hpp"
#include "SpriteDownloader.hpp"

namespace
{
    std::string ellipsize(const std::string &s, size_t maxChars)
    {
        if (s.size() <= maxChars)
            return s;
        return s.substr(0, maxChars - 3) + "...";
    }

}

void handleInput(AppState &state, Screen &activeScreen, SettingsDrawer &settingsDrawer, std::vector<SDL_GameController *> &pads)
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_QUIT)
        {
            state.running = false;
        }
        else if (event.type == SDL_CONTROLLERDEVICEADDED)
        {
            if (SDL_IsGameController(event.cdevice.which))
            {
                SDL_GameController *c = SDL_GameControllerOpen(event.cdevice.which);
                if (c != nullptr)
                    pads.push_back(c);
            }
        }
        else if (settingsDrawer.isBlockingInput())
        {
            settingsDrawer.handleEvent(event, state, state.hasUnsavedChanges);
        }
        else if (state.currentScreen != ScreenId::Welcome &&
                 ((event.type == SDL_CONTROLLERBUTTONDOWN &&
                   event.cbutton.button == SDL_CONTROLLER_BUTTON_START) ||
                  (event.type == SDL_JOYBUTTONDOWN &&
                   !SDL_IsGameController(event.jbutton.which) &&
                   (event.jbutton.button == 9 || event.jbutton.button == 10))))
        {
            settingsDrawer.open(state);
        }

        else
        {
            activeScreen.handleEvent(event, state);
        }
    }
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK);

    std::vector<SDL_GameController *> pads;
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
    {
        if (SDL_IsGameController(i))
        {
            SDL_GameController *c = SDL_GameControllerOpen(i);
            if (c != nullptr)
                pads.push_back(c);
        }
    }

    bool mochaReady = (Mocha_InitLibrary() == MOCHA_RESULT_SUCCESS);
    if (mochaReady)
    {
        Mocha_MountFS("storage_mlc01", nullptr, "/vol/storage_mlc01");
        Mocha_MountFS("storage_usb01", nullptr, "/vol/storage_usb01");
    }

    DualDisplay display;
    if (!display.init())
    {
        SDL_Quit();
        return 1;
    }

    TextRenderer text;
    text.init("romfs:/ThaleahFat.ttf");

    AppState state;

    FILE *skipFile = std::fopen("fs:/vol/external01/wiiu/apps/wsup/.skip_welcome", "r");
    if (skipFile != nullptr)
    {
        std::fclose(skipFile);
        state.currentScreen = ScreenId::SaveSelect;
        state.nextScreen = ScreenId::SaveSelect;
    }

    WelcomeScreen welcomeScreen;
    SaveSelectScreen saveSelectScreen;
    GoodbyeScreen goodbyeScreen;
    StorageScreen storageScreen;

    auto getScreen = [&](ScreenId id) -> Screen *
    {
        switch (id)
        {
        case ScreenId::Welcome:
            return &welcomeScreen;
        case ScreenId::SaveSelect:
            return &saveSelectScreen;
        case ScreenId::Storage:
            return &storageScreen;
        case ScreenId::Goodbye:
        default:
            return &goodbyeScreen;
        }
    };

    WsupSettings loadedSettings;
    if (SettingsManager::load(loadedSettings))
    {
        SettingsManager::applyToAppState(loadedSettings, state);
    }

    SettingsDrawer settingsDrawer;
    Screen *activeScreen = getScreen(state.currentScreen);

    bool wasDownloading = false;
    curl_global_init(CURL_GLOBAL_DEFAULT);
    SpriteDownloader spriteDownloader;
    settingsDrawer.onStartSpriteDownload = [&spriteDownloader]()
    {
        spriteDownloader.startAsync();
    };
    bool launchRequested = false;

    while (state.running)
    {
        bool isDownloading = spriteDownloader.isRunning();
        settingsDrawer.setDownloadStatus(isDownloading, spriteDownloader.getStatusLine());
        if (wasDownloading && !isDownloading)
        {
            state.spriteCacheDirty = true;
        }
        wasDownloading = isDownloading;

        settingsDrawer.update();

        handleInput(state, *activeScreen, settingsDrawer, pads);
                if (state.launchTitleId != 0 && !launchRequested)
        {
            launchRequested = true;
            _SYSLaunchTitleWithStdArgsInNoSplash(state.launchTitleId, nullptr);
        }

        activeScreen->update(state);
        settingsDrawer.update();

        SDL_Renderer *ren = display.renderer();
        activeScreen->render(ren, text, state);
        settingsDrawer.render(ren, text, state);

        if (state.toastFrames > 0 && !state.toastMessage.empty())
        {
            bool isError = (state.toastMessage.find("failed") != std::string::npos ||
                            state.toastMessage.find("Failed") != std::string::npos ||
                            state.toastMessage.find("Invalid") != std::string::npos);

            SDL_Color borderCol = isError ? SDL_Color{235, 75, 85, 255} : SDL_Color{55, 210, 125, 255};
            SDL_Rect toastBox = {290, 26, 700, 50};

            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, 18, 25, 40, 240);
            SDL_RenderFillRect(ren, &toastBox);
            SDL_SetRenderDrawColor(ren, borderCol.r, borderCol.g, borderCol.b, 255);
            SDL_RenderDrawRect(ren, &toastBox);

            text.drawCentered(ren, ellipsize(state.toastMessage, 46), 640, toastBox.y + 11, {245, 248, 255, 255}, 22);
            state.toastFrames--;
        }

        display.present();

        if (state.nextScreen != state.currentScreen)
        {
            state.currentScreen = state.nextScreen;
            activeScreen = getScreen(state.currentScreen);
        }
    }

    spriteDownloader.requestCancel();
    curl_global_cleanup();

    for (SDL_GameController *c : pads)
    {
        SDL_GameControllerClose(c);
    }
    if (mochaReady)
    {
        Mocha_UnmountFS("storage_mlc01");
        Mocha_UnmountFS("storage_usb01");
        Mocha_DeInitLibrary();
    }

    text.destroy();
    display.destroy();
    SDL_Quit();
    return 0;
}
