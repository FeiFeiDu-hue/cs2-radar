#pragma once
#include <cstdint>
#include <string>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <iostream>
#include <algorithm>
#include <cctype>

// Смещения по умолчанию — НЕПРОВЕРЕНЫ для вашей сборки.
// Взяты из публичного issue (сентябрь 2026) и могут быть неактуальны.
// Используйте offsets.txt для подстановки актуальных значений из cs2-dumper.
namespace offsets {

struct ClientOffsets {
    uintptr_t dwEntityList = 0x1A2D2B0;
    uintptr_t dwLocalPlayerPawn = 0x1A3E4C0;
    uintptr_t dwViewMatrix = 0x1A3D0E0;

    uintptr_t m_iHealth = 0x344;
    uintptr_t m_iTeamNum = 0x3C8;
    uintptr_t m_lifeState = 0x338;
    uintptr_t m_pGameSceneNode = 0x328;
    uintptr_t m_vecAbsOrigin = 0xD0;
    uintptr_t m_bDormant = 0xE8;

    uintptr_t entity_stride = 0x78;
    uintptr_t entity_ptr_offset = 0x10;
};

inline ClientOffsets g_client;

inline bool load_from_file(const std::string& path = "offsets.txt") {
    std::ifstream f(path);
    if (!f.is_open()) return false;

    std::string line;
    bool any = false;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        auto trim = [](std::string& s) {
            s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch) { return !std::isspace(ch); }));
            s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) { return !std::isspace(ch); }).base(), s.end());
        };
        trim(key);
        trim(val);
        try {
            uintptr_t v = std::stoull(val, nullptr, 0);
            if (key == "dwEntityList") { g_client.dwEntityList = v; any = true; }
            else if (key == "dwLocalPlayerPawn") { g_client.dwLocalPlayerPawn = v; any = true; }
            else if (key == "dwViewMatrix") { g_client.dwViewMatrix = v; any = true; }
            else if (key == "m_iHealth") { g_client.m_iHealth = v; any = true; }
            else if (key == "m_iTeamNum") { g_client.m_iTeamNum = v; any = true; }
            else if (key == "m_lifeState") { g_client.m_lifeState = v; any = true; }
            else if (key == "m_pGameSceneNode") { g_client.m_pGameSceneNode = v; any = true; }
            else if (key == "m_vecAbsOrigin") { g_client.m_vecAbsOrigin = v; any = true; }
            else if (key == "m_bDormant") { g_client.m_bDormant = v; any = true; }
            else if (key == "entity_stride") { g_client.entity_stride = v; any = true; }
            else if (key == "entity_ptr_offset") { g_client.entity_ptr_offset = v; any = true; }
        } catch (...) {
            std::cerr << "[offsets] bad value for key: " << key << "\n";
        }
    }
    return any;
}

} // namespace offsets