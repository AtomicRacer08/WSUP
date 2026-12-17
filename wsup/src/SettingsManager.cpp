#include "SettingsManager.hpp"
#include "AppState.hpp"
#include <algorithm>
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

    char line[512];
    while (std::fgets(line, sizeof(line), f)) {
        size_t len = std::strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        char* eq = std::strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char* key = line;
        const char* rawVal = eq + 1;
        int val = std::atoi(rawVal);

        if (std::strcmp(key, "safety_mode") == 0) {
            if (val == 1) outSettings.safetyMode = SafetyMode::Expert;
            else if (val == 2) outSettings.safetyMode = SafetyMode::Force;
            else outSettings.safetyMode = SafetyMode::Normal;
        } else if (std::strcmp(key, "force_confirmed") == 0) {
            outSettings.forceConfirmed = (val != 0);
        } else if (std::strcmp(key, "auto_backup") == 0) {
            outSettings.autoBackupOnSave = (val != 0);
        } else if (std::strcmp(key, "max_auto_backups") == 0) {
            if (val == 0 || val == 5 || val == 10) outSettings.maxAutoBackups = val;
        } else if (std::strcmp(key, "scan_scope") == 0) {
            // Legacy migration from v0.2
            outSettings.scanNand = (val != 1);
            outSettings.scanUsb  = (val != 2);
            outSettings.scanSd   = true;
        } else if (std::strcmp(key, "scan_nand") == 0) {
            outSettings.scanNand = (val != 0);
        } else if (std::strcmp(key, "scan_usb") == 0) {
            outSettings.scanUsb = (val != 0);
        } else if (std::strcmp(key, "scan_sd") == 0) {
            outSettings.scanSd = (val != 0);
        } else if (std::strcmp(key, "sd_scan_depth") == 0) {
            outSettings.sdScanDepth = std::clamp(val, 2, 10);
        } else {
            for (auto& entry : outSettings.customSdPaths) {
                if (entry.key == key) {
                    entry.path = rawVal;
                    break;
                }
            }
        }
    }
    std::fclose(f);

    // Ensure at least one source remains enabled
    if (!outSettings.scanNand && !outSettings.scanUsb && !outSettings.scanSd) {
        outSettings.scanNand = true;
        outSettings.scanUsb = true;
        outSettings.scanSd = true;
    }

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
    std::fprintf(f, "max_auto_backups=%d\n", settings.maxAutoBackups);
    std::fprintf(f, "scan_nand=%d\n", settings.scanNand ? 1 : 0);
    std::fprintf(f, "scan_usb=%d\n", settings.scanUsb ? 1 : 0);
    std::fprintf(f, "scan_sd=%d\n", settings.scanSd ? 1 : 0);
    std::fprintf(f, "sd_scan_depth=%d\n", std::clamp(settings.sdScanDepth, 2, 10));
    for (const auto& entry : settings.customSdPaths) {
        std::fprintf(f, "%s=%s\n", entry.key.c_str(), entry.path.c_str());
    }

    std::fflush(f);
    std::fclose(f);
    std::remove(path.c_str());
    return std::rename(tmpPath.c_str(), path.c_str()) == 0;
}

void SettingsManager::applyToAppState(const WsupSettings& settings, AppState& state) {
    state.settings = settings;
    state.safetyMode = settings.safetyMode;
    if (state.safetyMode == SafetyMode::Normal) {
        state.settings.autoBackupOnSave = true;
    }
}
