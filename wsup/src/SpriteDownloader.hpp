#pragma once
#include <atomic>
#include <string>
#include <thread>

class SpriteDownloader {
public:
    static constexpr int MAX_SPECIES = 807;

    SpriteDownloader() = default;
    ~SpriteDownloader();

    void startAsync();
    void requestCancel();
    bool isRunning() const { return running.load(); }
    std::string getStatusLine() const;

private:
    std::atomic<bool> running{false};
    std::atomic<bool> cancelRequested{false};
    std::atomic<int> currentIdx{0};
    std::atomic<int> downloadedCount{0};
    std::atomic<int> skippedCount{0};
    std::atomic<int> failedCount{0};
    std::thread worker;

    void runWorker();
    static std::string getSpritesDir();
};
