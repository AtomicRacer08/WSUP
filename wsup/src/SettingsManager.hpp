#pragma once
#include <string>

struct AppState;
enum class SafetyMode;

enum class ScanScope {
    Both = 0,
    UsbOnly = 1,
    NandOnly = 2
};

struct WsupSettings {
    SafetyMode safetyMode{};
    bool forceConfirmed = false;
    bool autoBackupOnSave = true;
    ScanScope scanScope = ScanScope::Both;
    int maxAutoBackups = 10;
};

class SettingsManager {
public:
    static bool load(WsupSettings& outSettings);
    static bool save(const WsupSettings& settings);
    static void applyToAppState(const WsupSettings& settings, AppState& state);

private:
    static std::string getSettingsPath();
};
