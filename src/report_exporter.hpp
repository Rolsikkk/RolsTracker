#pragma once
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <random>
#include <nlohmann/json.hpp>

namespace rt_report {

#ifndef ROLSTRACKER_REPORT_KEY
#define ROLSTRACKER_REPORT_KEY ""
#endif
static constexpr const char* REPORT_FORMAT = "rolstracker-report-v1";

inline std::string getReportSecret() {
    std::string key = ROLSTRACKER_REPORT_KEY;
    if (!key.empty()) return key;
    if (const char* envKey = std::getenv("ROLSTRACKER_REPORT_KEY")) {
        if (envKey[0] != '\0') return std::string(envKey);
    }
    return "";
}

// Minimal self-contained SHA-256 (zero external deps)
struct Sha256 {
    uint32_t h[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    uint8_t buf[64]{};
    size_t bufLen = 0;
    uint64_t totalBits = 0;

    static inline uint32_t rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32u - n)); }

    void transform(const uint8_t* block) {
        static constexpr uint32_t k[64] = {
            0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
            0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
            0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
            0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
            0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
            0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
            0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
            0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
        };
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(block[i * 4]) << 24) | (uint32_t(block[i * 4 + 1]) << 16) |
                   (uint32_t(block[i * 4 + 2]) << 8) | uint32_t(block[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + maj;
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    }

    void update(const uint8_t* data, size_t len) {
        totalBits += uint64_t(len) * 8;
        while (len > 0) {
            size_t take = std::min(len, 64 - bufLen);
            memcpy(buf + bufLen, data, take);
            bufLen += take; data += take; len -= take;
            if (bufLen == 64) { transform(buf); bufLen = 0; }
        }
    }

    std::vector<uint8_t> final() {
        uint8_t pad = 0x80;
        update(&pad, 1);
        uint8_t zero = 0;
        while (bufLen != 56) {
            size_t need = (bufLen < 56) ? (56 - bufLen) : (64 - bufLen);
            for (size_t i = 0; i < need; ++i) update(&zero, 1);
        }
        uint64_t bits = totalBits - 8 * (1 + ((bufLen >= 56) ? 0 : 0)); // unused
        (void)bits;
        return {};
    }

    static std::vector<uint8_t> digest(const uint8_t* data, size_t len) {
        Sha256 s;
        uint64_t bitLen = uint64_t(len) * 8;
        while (len > 0) {
            size_t take = std::min(len, size_t(64 - s.bufLen));
            memcpy(s.buf + s.bufLen, data, take);
            s.bufLen += take; data += take; len -= take;
            if (s.bufLen == 64) { s.transform(s.buf); s.bufLen = 0; }
        }
        s.buf[s.bufLen++] = 0x80;
        if (s.bufLen > 56) {
            while (s.bufLen < 64) s.buf[s.bufLen++] = 0;
            s.transform(s.buf);
            s.bufLen = 0;
        }
        while (s.bufLen < 56) s.buf[s.bufLen++] = 0;
        for (int i = 7; i >= 0; --i) s.buf[s.bufLen++] = uint8_t((bitLen >> (i * 8)) & 0xFF);
        s.transform(s.buf);

        std::vector<uint8_t> out(32);
        for (int i = 0; i < 8; ++i) {
            out[i * 4]     = uint8_t((s.h[i] >> 24) & 0xFF);
            out[i * 4 + 1] = uint8_t((s.h[i] >> 16) & 0xFF);
            out[i * 4 + 2] = uint8_t((s.h[i] >> 8) & 0xFF);
            out[i * 4 + 3] = uint8_t(s.h[i] & 0xFF);
        }
        return out;
    }
};

inline std::string toHex(const std::vector<uint8_t>& b) {
    static constexpr char hex[] = "0123456789abcdef";
    std::string out; out.reserve(b.size() * 2);
    for (uint8_t c : b) { out.push_back(hex[c >> 4]); out.push_back(hex[c & 0x0F]); }
    return out;
}

inline std::vector<uint8_t> encryptPayload(const std::string& plain, std::vector<uint8_t>& outNonce) {
    outNonce.resize(16);
    std::random_device rd;
    for (auto& x : outNonce) x = uint8_t(rd() & 0xFF);

    std::string secret = getReportSecret();
    if (secret.empty()) {
        secret.resize(32);
        for (auto& ch : secret) ch = char(rd() & 0xFF);
    }
    std::vector<uint8_t> out;
    out.reserve(6 + 16 + plain.size());
    // Header: "RTLOG1" + 16-byte nonce
    const char magic[6] = {'R','T','L','O','G','1'};
    out.insert(out.end(), magic, magic + 6);
    out.insert(out.end(), outNonce.begin(), outNonce.end());

    // SHA-256 CTR keystream XOR
    uint32_t counter = 0;
    size_t pos = 0;
    while (pos < plain.size()) {
        std::vector<uint8_t> seed;
        seed.insert(seed.end(), secret.begin(), secret.end());
        seed.insert(seed.end(), outNonce.begin(), outNonce.end());
        seed.push_back(uint8_t((counter >> 24) & 0xFF));
        seed.push_back(uint8_t((counter >> 16) & 0xFF));
        seed.push_back(uint8_t((counter >> 8) & 0xFF));
        seed.push_back(uint8_t(counter & 0xFF));
        auto ks = Sha256::digest(seed.data(), seed.size());
        size_t chunk = std::min(size_t(32), plain.size() - pos);
        for (size_t i = 0; i < chunk; ++i) {
            out.push_back(uint8_t(plain[pos + i]) ^ ks[i]);
        }
        pos += chunk;
        ++counter;
    }
    return out;
}

// Minimal pure-C++ CRC32 for valid ZIP entries
inline uint32_t crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 1) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return ~crc;
}

inline void putU16(std::vector<uint8_t>& v, uint16_t x) {
    v.push_back(uint8_t(x & 0xFF));
    v.push_back(uint8_t((x >> 8) & 0xFF));
}
inline void putU32(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back(uint8_t(x & 0xFF));
    v.push_back(uint8_t((x >> 8) & 0xFF));
    v.push_back(uint8_t((x >> 16) & 0xFF));
    v.push_back(uint8_t((x >> 24) & 0xFF));
}

struct ZipEntry { std::string name; std::vector<uint8_t> data; };

inline bool writeStoredZip(const std::string& zipPath, const std::vector<ZipEntry>& entries) {
    std::vector<uint8_t> out;
    struct Central { std::string name; uint32_t crc, size, offset; };
    std::vector<Central> centrals;

    for (const auto& e : entries) {
        uint32_t offset = uint32_t(out.size());
        uint32_t c = crc32(e.data.data(), e.data.size());
        uint32_t sz = uint32_t(e.data.size());

        putU32(out, 0x04034b50u); // Local file header
        putU16(out, 20);          // Version needed
        putU16(out, 0);           // Flags
        putU16(out, 0);           // Method: STORE
        putU16(out, 0); putU16(out, 0); // Time/Date
        putU32(out, c);
        putU32(out, sz);
        putU32(out, sz);
        putU16(out, uint16_t(e.name.size()));
        putU16(out, 0);
        out.insert(out.end(), e.name.begin(), e.name.end());
        out.insert(out.end(), e.data.begin(), e.data.end());

        centrals.push_back({e.name, c, sz, offset});
    }

    uint32_t cdOffset = uint32_t(out.size());
    for (const auto& c : centrals) {
        putU32(out, 0x02014b50u); // Central directory header
        putU16(out, 20); putU16(out, 20);
        putU16(out, 0); putU16(out, 0);
        putU16(out, 0); putU16(out, 0);
        putU32(out, c.crc);
        putU32(out, c.size);
        putU32(out, c.size);
        putU16(out, uint16_t(c.name.size()));
        putU16(out, 0); putU16(out, 0);
        putU16(out, 0); putU16(out, 0);
        putU32(out, 0);
        putU32(out, c.offset);
        out.insert(out.end(), c.name.begin(), c.name.end());
    }
    uint32_t cdSize = uint32_t(out.size()) - cdOffset;

    putU32(out, 0x06054b50u); // EOCD
    putU16(out, 0); putU16(out, 0);
    putU16(out, uint16_t(centrals.size()));
    putU16(out, uint16_t(centrals.size()));
    putU32(out, cdSize);
    putU32(out, cdOffset);
    putU16(out, 0);

    std::ofstream ofs(zipPath, std::ios::binary);
    if (!ofs.is_open()) return false;
    ofs.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
    return ofs.good();
}

inline std::string regReadString(HKEY root, const char* subkey, const char* valueName) {
    HKEY hk = NULL;
    if (RegOpenKeyExA(root, subkey, 0, KEY_READ, &hk) != ERROR_SUCCESS) return "";
    char buf[512]{};
    DWORD sz = sizeof(buf) - 1;
    DWORD type = 0;
    std::string res;
    if (RegQueryValueExA(hk, valueName, NULL, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS) {
        if (type == REG_SZ || type == REG_EXPAND_SZ) res = buf;
    }
    RegCloseKey(hk);
    return res;
}

inline nlohmann::json collectSystemSpecs(const std::string& appVersion, const std::string& installMode) {
    nlohmann::json sys;
    sys["appVersion"] = appVersion;
    sys["installMode"] = installMode;

    // Windows version from registry
    std::string prod = regReadString(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "ProductName");
    std::string disp = regReadString(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "DisplayVersion");
    std::string build = regReadString(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "CurrentBuild");
    sys["os"] = prod + (disp.empty() ? "" : " " + disp) + (build.empty() ? "" : " (build " + build + ")");

    // CPU
    std::string cpuName = regReadString(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString");
    SYSTEM_INFO si{};
    GetNativeSystemInfo(&si);
    sys["cpu"] = cpuName;
    sys["cpuThreads"] = si.dwNumberOfProcessors;

    // RAM
    MEMORYSTATUSEX ms{}; ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        sys["ramTotalMB"] = ms.ullTotalPhys / (1024 * 1024);
        sys["ramAvailMB"] = ms.ullAvailPhys / (1024 * 1024);
    }

    // GPU
    DISPLAY_DEVICEA dd{}; dd.cb = sizeof(dd);
    if (EnumDisplayDevicesA(NULL, 0, &dd, 0)) {
        sys["gpu"] = std::string(dd.DeviceString);
    }

    // Screen resolution
    sys["screen"] = std::to_string(GetSystemMetrics(SM_CXSCREEN)) + "x" + std::to_string(GetSystemMetrics(SM_CYSCREEN));

    // Hostname & exe path
    char host[128]{}; DWORD hlen = sizeof(host) - 1;
    GetComputerNameA(host, &hlen);
    sys["hostname"] = std::string(host);

    char exePath[MAX_PATH]{};
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    sys["exePath"] = std::string(exePath);

    return sys;
}

inline std::string exportEncryptedReportZip(const std::string& logPath, const std::string& appVersion, const std::string& installMode, std::string& outFileName, const std::string& logsDir = "") {
    // Timestamp
    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
    localtime_s(&tmBuf, &now);
    std::ostringstream tsStream;
    tsStream << std::put_time(&tmBuf, "%Y-%m-%d_%H-%M-%S");
    std::string ts = tsStream.str();

    auto readFileTail = [](const std::string& path, std::streamoff maxBytes) -> std::string {
        std::ifstream ifs(path, std::ios::binary);
        if (!ifs.is_open()) return "";
        ifs.seekg(0, std::ios::end);
        auto sz = ifs.tellg();
        if (sz > maxBytes) ifs.seekg(sz - maxBytes, std::ios::beg);
        else ifs.seekg(0, std::ios::beg);
        return std::string((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    };

    // Current session log (cap at 5 MB)
    std::string logText = readFileTail(logPath, 5 * 1024 * 1024);
    if (logText.empty()) logText = "(current session log empty or not found)";

    // Collect up to 3 most recent previous session logs (so crashes from prior runs are included!)
    nlohmann::json prevSessions = nlohmann::json::array();
    if (!logsDir.empty()) {
        std::vector<std::pair<FILETIME, std::pair<std::string, std::string>>> found;
        WIN32_FIND_DATAA fd{};
        std::string pattern = logsDir + "\\session_*.log";
        HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    std::string full = logsDir + "\\" + fd.cFileName;
                    if (_stricmp(full.c_str(), logPath.c_str()) != 0) {
                        found.push_back({fd.ftLastWriteTime, {std::string(fd.cFileName), full}});
                    }
                }
            } while (FindNextFileA(hFind, &fd));
            FindClose(hFind);
        }
        std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) {
            return CompareFileTime(&a.first, &b.first) > 0; // newest first
        });
        size_t take = std::min(size_t(3), found.size());
        for (size_t i = 0; i < take; ++i) {
            nlohmann::json item;
            item["name"] = found[i].second.first;
            item["log"] = readFileTail(found[i].second.second, 2 * 1024 * 1024);
            prevSessions.push_back(item);
        }
    }

    nlohmann::json report;
    report["format"] = REPORT_FORMAT;
    report["timestamp"] = ts;
    report["system"] = collectSystemSpecs(appVersion, installMode);
    report["logPath"] = logPath;
    report["log"] = logText;
    report["prevSessions"] = prevSessions;

    std::string plainJson = report.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
    std::vector<uint8_t> nonce;
    auto encrypted = encryptPayload(plainJson, nonce);
    auto encHash = toHex(Sha256::digest(encrypted.data(), encrypted.size()));

    nlohmann::json manifest;
    manifest["format"] = REPORT_FORMAT;
    manifest["version"] = appVersion;
    manifest["timestamp"] = ts;
    manifest["nonce"] = toHex(nonce);
    manifest["enc_sha256"] = encHash;
    std::string manifestStr = manifest.dump(2);

    char desktop[MAX_PATH]{};
    if (SHGetFolderPathA(NULL, CSIDL_DESKTOPDIRECTORY, NULL, 0, desktop) != S_OK) {
        return "";
    }
    outFileName = "RolsTracker_Report_" + ts + ".zip";
    std::string fullZipPath = std::string(desktop) + "\\" + outFileName;

    std::vector<ZipEntry> entries = {
        { "manifest.json", std::vector<uint8_t>(manifestStr.begin(), manifestStr.end()) },
        { "report.rtenc",  encrypted }
    };
    if (!writeStoredZip(fullZipPath, entries)) return "";
    return fullZipPath;
}

} // namespace rt_report
