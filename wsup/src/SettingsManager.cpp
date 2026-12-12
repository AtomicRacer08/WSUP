#include "SettingsManager.hpp"
#include "AppState.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <sys/stat.h>


std::string SettingsManager::getSettingsPath() {
    struct stat st{};
    if (stat("sd:/wiiu", &st) == 0) {
        mkdir("sd:/wiiu/apps", 0777);
        mkdir("sd:/wiiu/apps/wsup", 0777);
        return "sd:/wiiu/apps/wsup/settings.cfg";
    }
    mkdir("fs:/vol/external01/wiiu", 0777);
    mkdir("fs:/vol/external01/wiiu/apps", 0777);
    mkdir("fs:/vol/external01/wiiu/apps/wsup", 0777);
    return "fs:/vol/external01/wiiu/apps/wsup/settings.cfg";
}

bool SettingsManager::load(WsupSettings& outSettings) {
    outSettings = WsupSettings{};
    std::string path = getSettingsPath();
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) {
        return false; // First run: keep defaults
    }

    char line[128];
    while (std::fgets(line, sizeof(line), f)) {
        char* eq = std::strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char* key = line;
        int val = std::atoi(eq + 1);

        if (std::strcmp(key, "safety_mode") == 0) {
            if (val == 1) outSettings.safetyMode = SafetyMode::Expert;
            else if (val == 2) outSettings.safetyMode = SafetyMode::Force;
            else outSettings.safetyMode = SafetyMode::Normal;
        } else if (std::strcmp(key, "force_confirmed") == 0) {
            outSettings.forceConfirmed = (val != 0);
        } else if (std::strcmp(key, "auto_backup") == 0) {
            outSettings.autoBackupOnSave = (val != 0);
        } else if (std::strcmp(key, "scan_scope") == 0) {
            if (val == 1) outSettings.scanScope = ScanScope::UsbOnly;
            else if (val == 2) outSettings.scanScope = ScanScope::NandOnly;
            else outSettings.scanScope = ScanScope::Both;
        } else if (std::strcmp(key, "max_auto_backups") == 0) {
            if (val == 0 || val == 5 || val == 10) outSettings.maxAutoBackups = val;
        }
    }
    std::fclose(f);

    // Enforce safety invariant: Normal mode always keeps autoBackupOnSave ON
    if (outSettings.safetyMode == SafetyMode::Normal) {
        outSettings.autoBackupOnSave = true;
    }
    if (outSettings.safetyMode == SafetyMode::Force && !outSettings.forceConfirmed) {
        outSettings.safetyMode = SafetyMode::Expert;
    }
    return true;
}

bool SettingsManager::save(const WsupSettings& settings) {
    std::string path = getSettingsPath();
    std::string tmpPath = path + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "w");
    if (!f) return false;

    int modeInt = (settings.safetyMode == SafetyMode::Force) ? 2
                : (settings.safetyMode == SafetyMode::Expert) ? 1 : 0;
    bool autoBak = (settings.safetyMode == SafetyMode::Normal) ? true : settings.autoBackupOnSave;

    std::fprintf(f, "safety_mode=%d\n", modeInt);
    std::fprintf(f, "force_confirmed=%d\n", settings.forceConfirmed ? 1 : 0);
    std::fprintf(f, "auto_backup=%d\n", autoBak ? 1 : 0);
    std::fprintf(f, "scan_scope=%d\n", static_cast<int>(settings.scanScope));
    std::fprintf(f, "max_auto_backups=%d\n", settings.maxAutoBackups);

    std::fflush(f);
    std::fclose(f);
    std::remove(path.c_str());
    return std::rename(tmpPath.c_str(), path.c_str()) == 0;
}

void SettingsManager::applyToAppState(const WsupSettings& settings, AppState& state) {
    state.settings = settings;
    state.safetyMode = settings.safetyMode;
    if (state.safetyMode == SafetyMode::Normal)
    {
        state.settings.autoBackupOnSave = true;
    }
}
