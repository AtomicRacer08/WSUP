#include "SaveManager.hpp"
#include <cstdio>
#include <ctime>
#include <dirent.h>
#include <sys/stat.h>
#include <cctype>
#include <algorithm>

namespace
{
    constexpr size_t M2ENGAGE_FILE_SIZE = 147584;   // 0x24080
    constexpr size_t M2ENGAGE_SRAM_OFFSET = 0x4080; // 16512
    constexpr size_t GBA_SRAM_SIZE = 131072;        // 0x20000

    uint32_t readLE32(const uint8_t *p)
    {
        return static_cast<uint32_t>(p[0]) |
               (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) |
               (static_cast<uint32_t>(p[3]) << 24);
    }

    void writeLE32(uint8_t *p, uint32_t v)
    {
        p[0] = static_cast<uint8_t>(v & 0xFF);
        p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
        p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
    }

    bool lzo1xDecompress(const uint8_t *src, size_t srcLen, uint8_t *dst, size_t &dstLen)
    {
        size_t ip = 0, op = 0, outCap = dstLen;
        const uint8_t *mPos = nullptr;
        size_t t = 0;
        size_t dist = 0; // <-- Declare here at top of function!

        auto needIn = [&](size_t n)
        { return ip + n <= srcLen; };
        auto needOut = [&](size_t n)
        { return op + n <= outCap; };

        if (!needIn(1))
            return false;
        if (src[ip] > 17)
        {
            t = src[ip++] - 17;
            if (t < 4)
                goto match_next;
            if (!needIn(t) || !needOut(t))
                return false;
            while (t--)
                dst[op++] = src[ip++];
            goto first_literal_run;
        }

        while (true)
        {
            if (!needIn(1))
                return false;
            t = src[ip++];
            if (t >= 16)
                goto match;
            if (t == 0)
            {
                while (needIn(1) && src[ip] == 0)
                {
                    t += 255;
                    ip++;
                }
                if (!needIn(1))
                    return false;
                t += 15 + src[ip++];
            }
            t += 3;
            if (!needIn(t) || !needOut(t))
                return false;
            while (t--)
                dst[op++] = src[ip++];

        first_literal_run:
            if (!needIn(1))
                return false;
            t = src[ip++];
            if (t >= 16)
                goto match;
            if (!needIn(1))
                return false;
            dist = (1 + 0x0800) + (t >> 2) + (static_cast<size_t>(src[ip++]) << 2);
            if (dist > op || !needOut(3))
                return false;
            mPos = dst + op - dist;
            dst[op++] = *mPos++;
            dst[op++] = *mPos++;
            dst[op++] = *mPos++;
            goto match_done;

        match:
            while (true)
            {
                if (t >= 64)
                {
                    if (!needIn(1))
                        return false;
                    dist = 1 + ((t >> 2) & 7) + (static_cast<size_t>(src[ip++]) << 3);
                    if (dist > op)
                        return false;
                    mPos = dst + op - dist;
                    t = (t >> 5) - 1;
                }
                else if (t >= 32)
                {
                    t &= 31;
                    if (t == 0)
                    {
                        while (needIn(1) && src[ip] == 0)
                        {
                            t += 255;
                            ip++;
                        }
                        if (!needIn(1))
                            return false;
                        t += 31 + src[ip++];
                    }
                    if (!needIn(2))
                        return false;
                    dist = 1 + (static_cast<size_t>(src[ip]) >> 2) + (static_cast<size_t>(src[ip + 1]) << 6);
                    ip += 2;
                    if (dist > op)
                        return false;
                    mPos = dst + op - dist;
                }
                else if (t >= 16)
                {
                    dist = (t & 8) << 11;
                    t &= 7;
                    if (t == 0)
                    {
                        while (needIn(1) && src[ip] == 0)
                        {
                            t += 255;
                            ip++;
                        }
                        if (!needIn(1))
                            return false;
                        t += 7 + src[ip++];
                    }
                    if (!needIn(2))
                        return false;
                    dist += (static_cast<size_t>(src[ip]) >> 2) + (static_cast<size_t>(src[ip + 1]) << 6);
                    ip += 2;
                    if (dist == 0)
                    {
                        dstLen = op;
                        return ip <= srcLen;
                    }

                    dist += 0x4000;
                    if (dist > op)
                        return false;
                    mPos = dst + op - dist;
                }
                else
                {
                    if (!needIn(1))
                        return false;
                    dist = 1 + (t >> 2) + (static_cast<size_t>(src[ip++]) << 2);
                    if (dist > op || !needOut(2))
                        return false;
                    mPos = dst + op - dist;
                    dst[op++] = *mPos++;
                    dst[op++] = *mPos++;
                    goto match_done;
                }

                t += 2;
                if (!needOut(t))
                    return false;
                while (t--)
                    dst[op++] = *mPos++;

            match_done:
                t = src[ip - 2] & 3;
                if (t == 0)
                    break;

            match_next:
                if (!needIn(t) || !needOut(t))
                    return false;
                while (t--)
                    dst[op++] = src[ip++];
                if (!needIn(1))
                    return false;
                t = src[ip++];
            }
        }
    }

    void writeLE16(uint8_t *p, uint16_t v)
    {
        p[0] = static_cast<uint8_t>(v & 0xFF);
        p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    }

    uint16_t readLE16(const uint8_t *p)
    {
        return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
    }

    bool extractJagoombaSram(const std::vector<uint8_t> &sram128k, std::vector<uint8_t> &outSram32k)
    {
        if (sram128k.size() < 4 + 0x30)
            return false;
        uint32_t magic = readLE32(sram128k.data());
        if (magic != 0x57A731D8 && magic != 0x57A731D7)
            return false;

        // 4-byte STATEID magic followed by 48-byte (0x30) stateheader
        const size_t hdrOffset = 4;
        const size_t hdrSize = 0x30;

        uint16_t totalChunkSize = readLE16(sram128k.data() + hdrOffset + 0x00);   // 0x0248
        uint16_t chunkType = readLE16(sram128k.data() + hdrOffset + 0x02);        // 1 = SRAMSAVE
        uint32_t uncompressedSize = readLE32(sram128k.data() + hdrOffset + 0x04); // 0x8000 (32768)

        if (chunkType != 1 || totalChunkSize <= hdrSize || hdrOffset + totalChunkSize > sram128k.size())
        {
            return false;
        }

        const uint8_t *payload = sram128k.data() + hdrOffset + hdrSize; // offset 0x34 (0x40B4 in file)
        size_t payloadLen = totalChunkSize - hdrSize;

        if (uncompressedSize == 0)
        {
            if (payloadLen < 32768)
                return false;
            outSram32k.assign(payload, payload + 32768);
            return true;
        }

        if (uncompressedSize != 32768 && uncompressedSize != 32816)
            return false;
        outSram32k.resize(uncompressedSize);
        size_t outLen = uncompressedSize;
        return lzo1xDecompress(payload, payloadLen, outSram32k.data(), outLen) && outLen == uncompressedSize;
    }

    bool packJagoombaSram(std::vector<uint8_t> &sram128k, const std::vector<uint8_t> &sram32k)
    {
        if (sram128k.size() != GBA_SRAM_SIZE || sram32k.size() < 32768)
            return false;
        uint32_t magic = readLE32(sram128k.data());
        if (magic != 0x57A731D8 && magic != 0x57A731D7)
            return false;

        // Single LZO1X literal run of 32,768 bytes:
        // 0x00 + (128 * 0x00) + 0x6E -> 18 + (128 * 255) + 110 = 32,768 bytes
        std::vector<uint8_t> lzo;
        lzo.reserve(32910);
        lzo.push_back(0x00);
        for (int i = 0; i < 128; ++i)
        {
            lzo.push_back(0x00);
        }
        lzo.push_back(110); // 0x6E
        lzo.insert(lzo.end(), sram32k.begin(), sram32k.begin() + 32768);

        // LZO1X EOF marker (0x11, 0x00, 0x00) + 4-byte alignment padding
        lzo.push_back(0x11);
        lzo.push_back(0x00);
        lzo.push_back(0x00);
        while (lzo.size() % 4 != 0)
        {
            lzo.push_back(0x00);
        }

        // Verify round-trip decompression before touching the save file
        std::vector<uint8_t> verify(32768);
        size_t verifyLen = 32768;
        if (!lzo1xDecompress(lzo.data(), lzo.size(), verify.data(), verifyLen) || verifyLen != 32768)
        {
            return false;
        }

        const size_t hdrOffset = 4;
        const size_t hdrSize = 0x30;
        if (hdrOffset + hdrSize + lzo.size() > sram128k.size() - 256)
            return false;

        std::fill(sram128k.begin() + hdrOffset + hdrSize, sram128k.end() - 256, 0x00);

        uint8_t *hdr = sram128k.data() + hdrOffset;
        writeLE16(hdr + 0x00, static_cast<uint16_t>(hdrSize + lzo.size())); // totalChunkSize
        writeLE16(hdr + 0x02, 1);                                           // 1 = SRAMSAVE
        writeLE32(hdr + 0x04, 32768);                                       // uncompressed_size = 32768
        std::copy(lzo.begin(), lzo.end(), sram128k.begin() + hdrOffset + hdrSize);
        return true;
    }

    bool ensureDirectoryExists(const std::string &dirPath)
    {
        std::string current;
        size_t start = 0;

        if (dirPath.rfind("fs:/vol/", 0) == 0)
        {
            size_t volEnd = dirPath.find('/', 8);
            if (volEnd == std::string::npos)
                return true;
            current = dirPath.substr(0, volEnd);
            start = volEnd + 1;
        }

        while (start <= dirPath.size())
        {
            size_t slash = dirPath.find('/', start);
            std::string part = (slash == std::string::npos)
                                   ? dirPath.substr(start)
                                   : dirPath.substr(start, slash - start);

            if (!part.empty())
            {
                current += "/" + part;
                struct stat st{};
                if (stat(current.c_str(), &st) != 0)
                {
                    if (mkdir(current.c_str(), 0777) != 0)
                    {
                        return false;
                    }
                }
            }
            if (slash == std::string::npos)
                break;
            start = slash + 1;
        }
        return true;
    }

    std::string sanitizeFilenamePart(const std::string &input)
    {
        std::string out;
        for (char c : input)
        {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '_')
            {
                out.push_back(c);
            }
            else if (c == ' ')
            {
                out.push_back('_');
            }
        }
        return out.empty() ? "Trainer" : out;
    }

    bool copyFileAtomic(const std::string &srcPath, const std::string &dstPath)
    {
        FILE *src = std::fopen(srcPath.c_str(), "rb");
        if (!src)
            return false;

        std::string tmpPath = dstPath + ".tmp";
        FILE *dst = std::fopen(tmpPath.c_str(), "wb");
        if (!dst)
        {
            std::fclose(src);
            return false;
        }

        uint8_t chunk[16384];
        bool ok = true;
        while (true)
        {
            size_t n = std::fread(chunk, 1, sizeof(chunk), src);
            if (n > 0)
            {
                if (std::fwrite(chunk, 1, n, dst) != n)
                {
                    ok = false;
                    break;
                }
            }
            if (n < sizeof(chunk))
            {
                if (std::ferror(src))
                    ok = false;
                break;
            }
        }

        std::fclose(src);
        std::fflush(dst);
        std::fclose(dst);

        if (!ok)
        {
            std::remove(tmpPath.c_str());
            return false;
        }

        std::remove(dstPath.c_str());
        if (std::rename(tmpPath.c_str(), dstPath.c_str()) != 0)
        {
            std::remove(tmpPath.c_str());
            return false;
        }
        return true;
    }

    static void pruneOldAutoBackups(const std::string &targetDir, int maxAutoBackups)
    {
        if (maxAutoBackups <= 0)
        {
            return; // 0 = Unlimited
        }

        DIR *dir = opendir(targetDir.c_str());
        if (!dir)
        {
            return;
        }

        std::vector<std::string> autoFiles;
        struct dirent *ent = nullptr;
        while ((ent = readdir(dir)) != nullptr)
        {
            std::string name = ent->d_name;
            const std::string suffix = "_auto.bak";
            if (name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
                {
                    autoFiles.push_back(name);
                }
        }
        closedir(dir);

        std::sort(autoFiles.begin(), autoFiles.end());

        while (static_cast<int>(autoFiles.size()) > maxAutoBackups) 
        {
            remove((targetDir + "/" + autoFiles.front()).c_str());
            autoFiles.erase(autoFiles.begin());
        }
    }
}

bool SaveManager::isCandidateSave(const std::string &path, const std::string &filename, size_t &outSize)
{
    if (filename.find("shader") != std::string::npos || filename.find("SHADER") != std::string::npos)
    {
        return false;
    }

    struct stat st{};
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
    {
        return false;
    }

    off_t s = st.st_size;
    bool isM2Size = (s >= static_cast<off_t>(M2ENGAGE_FILE_SIZE) && s <= 151552);
    bool knownSize = (s == 32768 || s == 32816 || s == 65536 || s == 131072 ||
                      isM2Size || s == 524288 || s == 415232 ||
                      s == 483328 || s == 441856 || s == 445440);

    if (!knownSize)
    {
        return false;
    }

    outSize = static_cast<size_t>(s);
    return true;
}

bool SaveManager::loadSave(const std::string &path, LoadedSave &outLoaded)
{
    struct stat st{};
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
    {
        return false;
    }

    size_t size = static_cast<size_t>(st.st_size);

    FILE *dbg = std::fopen("fs:/vol/external01/wiiu/apps/wsup/debug.log", "a");
    if (dbg)
    {
        std::fprintf(dbg, "loadSave: %s (size=%zu)\n", path.c_str(), size);
    }

    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f)
    {
        return false;
    }

    std::vector<uint8_t> rawBuf(size);
    size_t totalRead = 0;
    while (totalRead < size)
    {
        size_t toRead = (size - totalRead > 16384) ? 16384 : (size - totalRead);
        size_t chunk = std::fread(rawBuf.data() + totalRead, 1, toRead, f);
        if (chunk == 0)
        {
            break;
        }
        totalRead += chunk;
    }
    std::fclose(f);

    if (totalRead != size)
    {
        return false;
    }

    outLoaded.filePath = path;
    outLoaded.isM2Engage = false;
    outLoaded.isJagoomba = false;

    if (rawBuf.size() >= M2ENGAGE_FILE_SIZE && rawBuf.size() <= 151552)
    {
        outLoaded.isM2Engage = true;
        rawBuf.assign(rawBuf.begin() + M2ENGAGE_SRAM_OFFSET,
                      rawBuf.begin() + M2ENGAGE_SRAM_OFFSET + GBA_SRAM_SIZE);
    }

    std::vector<uint8_t> unpacked32k;
    if (rawBuf.size() == GBA_SRAM_SIZE && extractJagoombaSram(rawBuf, unpacked32k))
    {
        outLoaded.isJagoomba = true;
        rawBuf = std::move(unpacked32k);
    }
    outLoaded.buffer = std::move(rawBuf);

    std::shared_ptr<uint8_t[]> nonOwning(std::shared_ptr<void>{}, outLoaded.buffer.data());
    outLoaded.sav = pksm::Sav::getSave(nonOwning, outLoaded.buffer.size());

    if (dbg)
    {
        std::fprintf(dbg, "  -> isM2=%d isJag=%d bufSize=%zu sav=%p\n",
                     outLoaded.isM2Engage, outLoaded.isJagoomba,
                     outLoaded.buffer.size(), (void *)outLoaded.sav.get());
        if (!outLoaded.sav && outLoaded.buffer.size() >= 0x2E00)
        {
            const uint8_t *b = outLoaded.buffer.data();
            std::fprintf(dbg, "  -> [0x288A]=%02X %02X %02X  [0x2D6C]=%02X %02X %02X\n",
                         b[0x288A], b[0x288B], b[0x288C], b[0x2D6C], b[0x2D6D], b[0x2D6E]);
        }

        std::fclose(dbg);
    }

    if (!outLoaded.sav)
    {
        outLoaded.buffer.clear();
        return false;
    }

    return true;
}

std::string SaveManager::versionToName(pksm::GameVersion v)
{
    switch (v)
    {
    case pksm::GameVersion::RD:
        return "Pokemon Red";
    case pksm::GameVersion::GN:
        return "Pokemon Green";
    case pksm::GameVersion::BU:
        return "Pokemon Blue";
    case pksm::GameVersion::YW:
        return "Pokemon Yellow";
    case pksm::GameVersion::GD:
        return "Pokemon Gold";
    case pksm::GameVersion::SV:
        return "Pokemon Silver";
    case pksm::GameVersion::C:
        return "Pokemon Crystal";
    case pksm::GameVersion::R:
        return "Pokemon Ruby";
    case pksm::GameVersion::S:
        return "Pokemon Sapphire";
    case pksm::GameVersion::E:
        return "Pokemon Emerald";
    case pksm::GameVersion::FR:
        return "Pokemon FireRed";
    case pksm::GameVersion::LG:
        return "Pokemon LeafGreen";
    case pksm::GameVersion::D:
        return "Pokemon Diamond";
    case pksm::GameVersion::P:
        return "Pokemon Pearl";
    case pksm::GameVersion::Pt:
        return "Pokemon Platinum";
    case pksm::GameVersion::HG:
        return "Pokemon HeartGold";
    case pksm::GameVersion::SS:
        return "Pokemon SoulSilver";
    case pksm::GameVersion::B:
        return "Pokemon Black";
    case pksm::GameVersion::W:
        return "Pokemon White";
    case pksm::GameVersion::B2:
        return "Pokemon Black 2";
    case pksm::GameVersion::W2:
        return "Pokemon White 2";
    case pksm::GameVersion::X:
        return "Pokemon X";
    case pksm::GameVersion::Y:
        return "Pokemon Y";
    case pksm::GameVersion::OR:
        return "Pokemon Omega Ruby";
    case pksm::GameVersion::AS:
        return "Pokemon Alpha Sapphire";
    case pksm::GameVersion::SN:
        return "Pokemon Sun";
    case pksm::GameVersion::MN:
        return "Pokemon Moon";
    case pksm::GameVersion::US:
        return "Pokemon Ultra Sun";
    case pksm::GameVersion::UM:
        return "Pokemon Ultra Moon";
    default:
        return "Unknown Save";
    }
}

std::string SaveManager::versionToFolderName(pksm::GameVersion v)
{
    std::string name = versionToName(v);
    for (char &c : name)
    {
        if (c == ' ')
            c = '_';
    }
    return name;
}

std::string SaveManager::refineGameName(const std::string &savePath, pksm::GameVersion v)
{
    std::string baseName = versionToName(v);
    if (v != pksm::GameVersion::GD && v != pksm::GameVersion::RD)
    {
        return baseName;
    }

    size_t savePos = savePath.find("/usr/save/");
    if (savePos == std::string::npos)
    {
        return baseName;
    }

    std::string rootPrefix = savePath.substr(0, savePos);
    std::string rest = savePath.substr(savePos + 10);
    size_t slash1 = rest.find('/');
    if (slash1 == std::string::npos)
        return baseName;
    size_t slash2 = rest.find('/', slash1 + 1);
    if (slash2 == std::string::npos)
        return baseName;

    std::string titleDir = rootPrefix + "/usr/title/" + rest.substr(0, slash2);

    auto containsInsensitive = [](const std::string &haystack, const std::string &needle) -> bool
    {
        if (needle.empty() || haystack.size() < needle.size())
            return false;
        for (size_t i = 0; i <= haystack.size() - needle.size(); ++i)
        {
            bool match = true;
            for (size_t j = 0; j < needle.size(); ++j)
            {
                if (std::tolower(static_cast<unsigned char>(haystack[i + j])) !=
                    std::tolower(static_cast<unsigned char>(needle[j])))
                {
                    match = false;
                    break;
                }
            }
            if (match)
                return true;
        }
        return false;
    };

    // Tier 1: Check meta/meta.xml (English "Silver"/"Blue" and German "Silber"/"Blau")
    std::string metaPath = titleDir + "/meta/meta.xml";
    FILE *mf = std::fopen(metaPath.c_str(), "rb");
    if (mf)
    {
        std::string xml(8192, '\0');
        size_t n = std::fread(&xml[0], 1, xml.size(), mf);
        std::fclose(mf);
        xml.resize(n);

        if (v == pksm::GameVersion::GD &&
            (containsInsensitive(xml, "silver") || containsInsensitive(xml, "silber")))
        {
            return "Pokemon Silver";
        }
        if (v == pksm::GameVersion::RD &&
            (containsInsensitive(xml, "blue") || containsInsensitive(xml, "blau")))
        {
            return "Pokemon Blue";
        }
    }

    // Tier 2: Scan content/rom.bin or content/alldata.bin header for internal GBC/GB ROM code
    const char *romCandidates[2] = {"/content/rom.bin", "/content/alldata.bin"};
    for (const char *rel : romCandidates)
    {
        std::string romPath = titleDir + rel;
        FILE *rf = std::fopen(romPath.c_str(), "rb");
        if (!rf)
            continue;

        std::string hdr(131072, '\0');
        size_t n = std::fread(&hdr[0], 1, hdr.size(), rf);
        std::fclose(rf);
        hdr.resize(n);

        if (v == pksm::GameVersion::GD &&
            (hdr.find("POKEMON_SLV") != std::string::npos ||
             hdr.find("AAUD") != std::string::npos ||
             hdr.find("AAUE") != std::string::npos))
        {
            return "Pokemon Silver";
        }
        if (v == pksm::GameVersion::RD &&
            (hdr.find("POKEMON BLUE") != std::string::npos ||
             hdr.find("POKEMON BLAU") != std::string::npos))
        {
            return "Pokemon Blue";
        }
    }

    return baseName;
}

bool SaveManager::hasAnyBackup(const std::string &folderName)
{
    if (folderName.empty())
        return false;
    std::string dirPath = "fs:/vol/external01/wiiu/apps/wsup/backups/" + folderName;
    DIR *dir = opendir(dirPath.c_str());
    if (!dir)
        return false;

    bool found = false;
    struct dirent *ent = nullptr;
    while ((ent = readdir(dir)) != nullptr)
    {
        std::string name = ent->d_name;
        if (name.size() > 4 && name.substr(name.size() - 4) == ".bak")
        {
            found = true;
            break;
        }
    }
    closedir(dir);
    return found;
}

bool SaveManager::createBackup(const SaveSlotInfo &slot, std::string &outBackupFilename,
                               bool isAuto, int maxAutoBackups)
{
    if (!slot.isValid || slot.filePath.empty())
    {
        return false;
    }

    LoadedSave check;
    if (!loadSave(slot.filePath, check))
    {
        return false;
    }

    std::string folder = slot.folderName.empty()
                             ? versionToFolderName(check.sav->version())
                             : slot.folderName;

    std::string targetDir = "fs:/vol/external01/wiiu/apps/wsup/backups/" + folder;
    if (!ensureDirectoryExists(targetDir))
    {
        return false;
    }

    std::time_t now = std::time(nullptr);
    std::tm *tmInfo = std::localtime(&now);
    char timeBuf[32] = "00000000_000000";
    if (tmInfo)
    {
        std::strftime(timeBuf, sizeof(timeBuf), "%Y%m%d_%H%M%S", tmInfo);
    }

    std::string safeTrainer = sanitizeFilenamePart(slot.trainerName);
    outBackupFilename = std::string(timeBuf) + "_" + safeTrainer + (isAuto ? "_auto.bak" : ".bak");
    std::string dstPath = targetDir + "/" + outBackupFilename;

    std::string tmpPath = dstPath + ".tmp";
    FILE *f = fopen(tmpPath.c_str(), "wb");
    if (!f)
    {
        return false;
    }

    size_t written = fwrite(check.buffer.data(), 1, check.buffer.size(), f);
    fflush(f);
    fclose(f);

    if (written != check.buffer.size())
    {
        remove(tmpPath.c_str());
        return false;
    }

    remove(dstPath.c_str());
    if (rename(tmpPath.c_str(), dstPath.c_str()) != 0)
    {
        return false;
    }

    if (isAuto)
    {
        pruneOldAutoBackups(targetDir, maxAutoBackups);
    }
    return true;
}

bool SaveManager::writeSaveBuffer(const std::string &targetPath, const std::vector<uint8_t> &cleanBuffer)
{
    if (targetPath.empty() || cleanBuffer.empty())
    {
        return false;
    }

    std::vector<uint8_t> existing;
    struct stat st{};
    if (stat(targetPath.c_str(), &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0)
    {
        size_t sz = static_cast<size_t>(st.st_size);
        FILE *rf = std::fopen(targetPath.c_str(), "rb");
        if (rf)
        {
            existing.resize(sz);
            size_t totalRead = 0;
            while (totalRead < sz)
            {
                size_t toRead = (sz - totalRead > 16384) ? 16384 : (sz - totalRead);
                size_t chunk = std::fread(existing.data() + totalRead, 1, toRead, rf);
                if (chunk == 0)
                    break;
                totalRead += chunk;
            }
            std::fclose(rf);
            if (totalRead != sz)
            {
                existing.clear();
            }
        }
    }

    std::vector<uint8_t> finalBytes = cleanBuffer;
    if (existing.size() >= M2ENGAGE_FILE_SIZE && existing.size() <= 151552)
    {
        std::vector<uint8_t> sram128k(
            existing.begin() + M2ENGAGE_SRAM_OFFSET,
            existing.begin() + M2ENGAGE_SRAM_OFFSET + GBA_SRAM_SIZE);

        if (cleanBuffer.size() == GBA_SRAM_SIZE)
        {
            sram128k = cleanBuffer;
        }
        else if (!packJagoombaSram(sram128k, cleanBuffer))
        {
            return false;
        }

        std::copy(sram128k.begin(), sram128k.end(), existing.begin() + M2ENGAGE_SRAM_OFFSET);
        finalBytes = std::move(existing);
    }
    else if (existing.size() == GBA_SRAM_SIZE && cleanBuffer.size() < GBA_SRAM_SIZE)
    {
        if (!packJagoombaSram(existing, cleanBuffer))
        {
            return false;
        }
        finalBytes = std::move(existing);
    }

    std::string tmpPath = targetPath + ".tmp";
    FILE *wf = std::fopen(tmpPath.c_str(), "wb");
    if (!wf)
    {
        return false;
    }

    size_t written = std::fwrite(finalBytes.data(), 1, finalBytes.size(), wf);
    std::fflush(wf);
    std::fclose(wf);

    if (written != finalBytes.size())
    {
        std::remove(tmpPath.c_str());
        return false;
    }

    std::remove(targetPath.c_str());
    if (std::rename(tmpPath.c_str(), targetPath.c_str()) != 0)
    {
        return false;
    }

    // Clear m2engage suspend/restore-point files (data_000..data_007) so Wii U VC cold-boots into the updated SRAM
    if (finalBytes.size() == M2ENGAGE_FILE_SIZE)
    {
        size_t slashPos = targetPath.find_last_of('/');
        if (slashPos != std::string::npos)
        {
            std::string saveDir = targetPath.substr(0, slashPos + 1);
            for (int slot = 0; slot <= 7; ++slot)
            {
                std::string stateFile = saveDir + "data_00" + std::to_string(slot) + "_0000.bin";
                std::remove(stateFile.c_str());
            }
        }
    }

    return true;
}

bool SaveManager::restoreBackup(const SaveSlotInfo &targetSlot, const std::string &backupFilePath)
{
    if (!targetSlot.isValid || targetSlot.filePath.empty() || backupFilePath.empty())
    {
        return false;
    }

    LoadedSave Incoming;
    if (!SaveManager::loadSave(backupFilePath, Incoming))
    {
        return false;
    }

    LoadedSave Current;
    if (!SaveManager::loadSave(targetSlot.filePath, Current))
    {
        return false;
    }

    if (Incoming.sav->version() != Current.sav->version())
    {
        return false;
    }

    std::string safetyBackupName;
    if (!SaveManager::createBackup(targetSlot, safetyBackupName))
    {
        return false;
    }

    return SaveManager::writeSaveBuffer(targetSlot.filePath, Incoming.buffer);
}

std::vector<BackupEntry> SaveManager::listBackupsForGame(const std::string &folderName)
{
    std::vector<BackupEntry> entries;
    if (folderName.empty())
    {
        return entries;
    }

    std::string dirPath = "fs:/vol/external01/wiiu/apps/wsup/backups/" + folderName;
    DIR *dir = opendir(dirPath.c_str());
    if (!dir)
    {
        return entries;
    }

    struct dirent *ent = nullptr;
    while ((ent = readdir(dir)) != nullptr)
    {
        if (ent->d_name[0] == '.')
            continue;
        std::string name = ent->d_name;
        if (name.size() > 4 && name.substr(name.size() - 4) == ".tmp")
            continue;

        std::string fullPath = dirPath + "/" + name;
        struct stat st{};
        if (stat(fullPath.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
            continue;

        BackupEntry entry;
        entry.filename = name;
        entry.fullPath = fullPath;
        entry.fileSize = static_cast<size_t>(st.st_size);
        entries.push_back(std::move(entry));
    }
    closedir(dir);

    std::sort(entries.begin(), entries.end(), [](const BackupEntry &a, const BackupEntry &b)
              { return a.filename > b.filename; });

    return entries;
}
