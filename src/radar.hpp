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

// Отбраковывает 0, мусор и неканонические адреса (0xffffffff..., kernel space).
static inline bool valid_ptr(uintptr_t p) {
    return p >= 0x10000ULL && p < 0x7FFFFFFFFFFFULL;
}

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
        if (!entity_list || !valid_ptr(*entity_list)) {
            std::cout << "[dbg] entity_list invalid\n";
            return out;
        }

        auto local_pawn = mem.read<uintptr_t>(base + offsets::g_client.dwLocalPlayerPawn);
        if (!local_pawn || !valid_ptr(*local_pawn)) {
            std::cout << "[dbg] local_pawn invalid\n";
            return out;
        }
        auto local_team = mem.read<uint8_t>(*local_pawn + offsets::g_client.m_iTeamNum);
        if (!local_team) return out;

        for (int i = 1; i <= cfg.max_entities; ++i) {
            auto chunk = mem.read<uintptr_t>(*entity_list + 0x10 + 8 * (i >> 9));
            if (!chunk || !valid_ptr(*chunk)) {
                if (i <= 8) std::cout << "[dbg] i=" << i << " chunk invalid\n";
                continue;
            }

            auto pawn_ptr = mem.read<uintptr_t>(*chunk + 0x70 * (i & 0x1FF));
            if (!pawn_ptr || !valid_ptr(*pawn_ptr)) {
                if (i <= 8) std::cout << "[dbg] i=" << i << " pawn invalid (raw=0x"
                                      << std::hex << (pawn_ptr ? *pawn_ptr : 0)
                                      << std::dec << ")\n";
                continue;
            }

            auto node = mem.read<uintptr_t>(*pawn_ptr + offsets::g_client.m_pGameSceneNode);
            if (!node || !valid_ptr(*node)) {
                if (i <= 8) std::cout << "[dbg] i=" << i << " node invalid\n";
                continue;
            }

            auto dormant    = mem.read<bool>(*node + offsets::g_client.m_bDormant);
            auto life_state = mem.read<uint8_t>(*pawn_ptr + offsets::g_client.m_lifeState);
            auto team       = mem.read<uint8_t>(*pawn_ptr + offsets::g_client.m_iTeamNum);
            auto health     = mem.read<int>(*pawn_ptr + offsets::g_client.m_iHealth);

            if (i <= 8) {
                std::cout << "[dbg] i=" << i
                          << " pawn=0x" << std::hex << *pawn_ptr << std::dec
                          << " dormant=" << (dormant ? (int)*dormant : -1)
                          << " life="   << (life_state ? (int)*life_state : -1)
                          << " team="   << (team ? (int)*team : -1)
                          << " hp="     << (health ? *health : -1)
                          << "\n";
            }

            if (!dormant || *dormant) continue;
            if (!life_state || *life_state != 0) continue;
            if (!team) continue;
            if (cfg.team_only && *team == *local_team) continue;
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
