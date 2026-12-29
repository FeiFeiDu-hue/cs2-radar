#pragma once
#include "memory.hpp"
#include "offsets.hpp"
#include "imgui.h"
#include <vector>
#include <optional>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <iostream>

struct Vec3 { float x, y, z; };

struct PlayerInfo {
    uintptr_t pawn;
    Vec3 origin;
    uint8_t team;
    int health;
};

class Radar {
public:
    struct Config {
        float range = 3000.0f;
        float size = 180.0f;
        bool team_only = false;
        int max_entities = 64;
    } cfg;

    std::vector<PlayerInfo> read_players(const ProcessMemory& mem) const {
        std::vector<PlayerInfo> out;
        if (!mem.attached()) return out;
        const uintptr_t base = mem.module_base();

        auto entity_list = mem.read<uintptr_t>(base + offsets::g_client.dwEntityList);
        if (!entity_list || *entity_list == 0) {
            std::cout << "[dbg] entity_list=0x0 (read failed)\n";
            return out;
        }
        std::cout << "[dbg] entity_list=0x" << std::hex << *entity_list << std::dec << "\n";

        auto local_pawn = mem.read<uintptr_t>(base + offsets::g_client.dwLocalPlayerPawn);
        if (!local_pawn || *local_pawn == 0) {
            std::cout << "[dbg] local_pawn=0x0 (read failed)\n";
            return out;
        }

        auto local_team = mem.read<uint8_t>(*local_pawn + offsets::g_client.m_iTeamNum);
        if (!local_team) {
            std::cout << "[dbg] local_team read failed\n";
            return out;
        }
        std::cout << "[dbg] local_pawn=0x" << std::hex << *local_pawn
                  << " local_team=" << std::dec << (int)*local_team << "\n";

        for (int i = 1; i <= cfg.max_entities; ++i) {
            auto chunk = mem.read<uintptr_t>(*entity_list + 0x10 + 8 * (i >> 9));
            if (!chunk || *chunk == 0) {
                if (i <= 8) std::cout << "[dbg] i=" << i << " chunk=0x0\n";
                continue;
            }

            auto pawn_ptr = mem.read<uintptr_t>(*chunk + 0x78 * (i & 0x1FF));
            if (i <= 8) std::cout << "[dbg] i=" << i
                << " chunk=0x" << std::hex << *chunk
                << " pawn=0x" << (pawn_ptr ? *pawn_ptr : 0) << std::dec << "\n";
            if (!pawn_ptr || *pawn_ptr == 0) continue;

            auto node = mem.read<uintptr_t>(*pawn_ptr + offsets::g_client.m_pGameSceneNode);
            if (!node || *node == 0) continue;

            auto dormant = mem.read<bool>(*node + offsets::g_client.m_bDormant);
            if (!dormant || *dormant) continue;

            auto life_state = mem.read<uint8_t>(*pawn_ptr + offsets::g_client.m_lifeState);
            if (!life_state || *life_state != 0) continue;

            auto team = mem.read<uint8_t>(*pawn_ptr + offsets::g_client.m_iTeamNum);
            if (!team) continue;
            if (cfg.team_only && *team == *local_team) continue;

            auto health = mem.read<int>(*pawn_ptr + offsets::g_client.m_iHealth);
            if (!health || *health <= 0 || *health > 100) continue;

            auto origin = mem.read<Vec3>(*node + offsets::g_client.m_vecAbsOrigin);
            if (!origin) continue;

            if (!std::isfinite(origin->x) || !std::isfinite(origin->y) || !std::isfinite(origin->z)) continue;
            if (std::fabs(origin->x) > 20000.0f || std::fabs(origin->y) > 20000.0f) continue;

            out.push_back({ *pawn_ptr, *origin, *team, *health });
        }
        return out;
    }

    void draw(const std::vector<PlayerInfo>& players, const ProcessMemory& mem) const {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos();
        float half = cfg.size * 0.5f;
        ImVec2 center = { p.x + half, p.y + half };

        dl->AddRectFilled(p, { p.x + cfg.size, p.y + cfg.size }, IM_COL32(15, 15, 15, 220));
        dl->AddRect(p, { p.x + cfg.size, p.y + cfg.size }, IM_COL32(80, 80, 80, 255));

        float scale = half / cfg.range;

        for (const auto& pl : players) {
            float dx = pl.origin.x * scale;
            float dy = pl.origin.y * scale;
            ImVec2 screen = { center.x + dx, center.y - dy };
            ImU32 color = (pl.team == 2) ? IM_COL32(255, 80, 80, 255)
                                         : IM_COL32(80, 160, 255, 255);
            dl->AddCircleFilled(screen, 3.0f, color);
        }
    }
};
