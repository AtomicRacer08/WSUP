#include "SpriteDownloader.hpp"
#include <curl/curl.h>
#include <cstdio>
#include <sys/stat.h>

namespace {
    size_t writeFileCallback(void* ptr, size_t size, size_t nmemb, void* stream) {
        FILE* f = static_cast<FILE*>(stream);
        return std::fwrite(ptr, size, nmemb, f);
    }

    bool fileExistsAndNonEmpty(const std::string& path) {
        struct stat st{};
        return (stat(path.c_str(), &st) == 0 && st.st_size > 0);
    }
}

SpriteDownloader::~SpriteDownloader() {
    requestCancel();
    if (worker.joinable()) {
        worker.join();
    }
}

std::string SpriteDownloader::getSpritesDir() {
    struct stat st{};
    if (stat("sd:/wiiu", &st) == 0) {
        mkdir("sd:/wiiu/apps", 0777);
        mkdir("sd:/wiiu/apps/wsup", 0777);
        mkdir("sd:/wiiu/apps/wsup/sprites", 0777);
        return "sd:/wiiu/apps/wsup/sprites";
    }
    mkdir("fs:/vol/external01/wiiu", 0777);
    mkdir("fs:/vol/external01/wiiu/apps", 0777);
    mkdir("fs:/vol/external01/wiiu/apps/wsup", 0777);
    mkdir("fs:/vol/external01/wiiu/apps/wsup/sprites", 0777);
    return "fs:/vol/external01/wiiu/apps/wsup/sprites";
}

void SpriteDownloader::startAsync() {
    if (running.load()) return;
    if (worker.joinable()) worker.join();

    cancelRequested.store(false);
    currentIdx.store(0);
    downloadedCount.store(0);
    skippedCount.store(0);
    failedCount.store(0);
    running.store(true);

    worker = std::thread(&SpriteDownloader::runWorker, this);
}

void SpriteDownloader::requestCancel() {
    cancelRequested.store(true);
}

void SpriteDownloader::runWorker() {
    std::string dir = getSpritesDir();
    CURL* curl = curl_easy_init();
    if (!curl) {
        running.store(false);
        return;
    }

    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeFileCallback);

    for (int id = 1; id <= MAX_SPECIES; ++id) {
        if (cancelRequested.load()) break;
        currentIdx.store(id);

        std::string finalPath = dir + "/" + std::to_string(id) + ".png";
        if (fileExistsAndNonEmpty(finalPath)) {
            skippedCount.fetch_add(1);
            continue;
        }

        std::string tmpPath = finalPath + ".tmp";
        FILE* out = std::fopen(tmpPath.c_str(), "wb");
        if (!out) {
            failedCount.fetch_add(1);
            continue;
        }

        std::string host = "raw";
        host += ".githubusercontent.com";
        std::string url = "https://" + host + "/PokeAPI/sprites/master/sprites/pokemon/" +
                          std::to_string(id) + ".png";
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, out);

        CURLcode res = curl_easy_perform(curl);
        long httpCode = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
        std::fclose(out);

        if (res == CURLE_OK && httpCode == 200 && fileExistsAndNonEmpty(tmpPath)) {
            std::remove(finalPath.c_str());
            std::rename(tmpPath.c_str(), finalPath.c_str());
            downloadedCount.fetch_add(1);
        } else {
            std::remove(tmpPath.c_str());
            failedCount.fetch_add(1);
        }
    }

    curl_easy_cleanup(curl);
    running.store(false);
}

std::string SpriteDownloader::getStatusLine() const {
    int cur = currentIdx.load();
    int dl = downloadedCount.load();
    int skip = skippedCount.load();
    int fail = failedCount.load();

    if (running.load() == true)
    {
        return "Downloading " + std::to_string(cur) + "/" + std::to_string(MAX_SPECIES) +
                         " (" + std::to_string(dl) + " new, " + std::to_string(skip) + " cached)";
    }

    if (!running.load() && cur > 0)
    {
        return "Done! " + std::to_string(dl) + " new, " + std::to_string(skip) +
                       " cached, " + std::to_string(fail) + " failed";
    }
    return "";
}
