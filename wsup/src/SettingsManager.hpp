#pragma once
#include <string>
#include <vector>

struct AppState;
enum class SafetyMode;

struct CustomPathEntry {
    std::string key;
    std::string label;
    std::string path;
};

struct WsupSettings {
    SafetyMode safetyMode{};
    bool forceConfirmed = false;
    bool autoBackupOnSave = true;
    int maxAutoBackups = 10;

    // Save Scan Settings (modular & persisted in settings.cfg)
    bool scanNand = true;
    bool scanUsb = true;
    bool scanSd = true;
    int sdScanDepth = 5; // 2..10
    std::vector<CustomPathEntry> customSdPaths = {
        { "custom_retroarch_path", "RETROARCH", "" },
        { "custom_maelle_path",    "MAELLE",    "" }
    };
};

class SettingsManager {
public:
    static bool load(WsupSettings& outSettings);
    static bool save(const WsupSettings& settings);
    static void applyToAppState(const WsupSettings& settings, AppState& state);

private:
    static std::string getSettingsPath();
};
