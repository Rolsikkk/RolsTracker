#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <algorithm>
#include "report_exporter.hpp"

namespace rt_live {

inline std::string getRawHwidSeed() {
    std::string guid;
    HKEY hKey = NULL;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {
        char buf[256] = {};
        DWORD size = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExA(hKey, "MachineGuid", NULL, &type, reinterpret_cast<LPBYTE>(buf), &size) == ERROR_SUCCESS && type == REG_SZ) {
            guid.assign(buf);
        }
        RegCloseKey(hKey);
    }

    DWORD volSerial = 0;
    GetVolumeInformationA("C:\\", NULL, 0, &volSerial, NULL, NULL, NULL, 0);

    char compName[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD compLen = sizeof(compName);
    GetComputerNameA(compName, &compLen);

    std::string seed = guid + "|" + std::to_string(volSerial) + "|" + compName;
    if (seed.size() < 4) seed = "rolstracker-fallback-seed";
    return seed;
}

inline std::string sha256Hex(const std::string& input) {
    auto digest = rt_report::Sha256::digest(reinterpret_cast<const uint8_t*>(input.data()), input.size());
    return rt_report::toHex(digest);
}

struct LiveIdentity {
    std::string roomId;      // 12 hex chars derived from HWID (safe to share in URL)
    std::string writeToken;  // 32 hex chars derived from HWID (never exposed publicly)
    std::string url;         // https://rolsik.bond/live/<roomId>
};

inline const LiveIdentity& getIdentity() {
    static LiveIdentity id = []() {
        LiveIdentity res;
        std::string seed = getRawHwidSeed();
        res.roomId = sha256Hex("rt-live-room-v1:" + seed).substr(0, 12);
        res.writeToken = sha256Hex("rt-live-write-v1:" + seed).substr(0, 32);
        res.url = "https://rolsik.bond/live/" + res.roomId;
        return res;
    }();
    return id;
}

} // namespace rt_live
