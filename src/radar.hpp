#pragma once
#include "memory.hpp"
#include "offsets.hpp"
#include "imgui.h"
#include <vector>
#include <optional>
#include <cmath>
#include <cstdio>

struct Vec3 {
    float x, y, z;
};

struct PlayerInfo {
    uintptr_t pawn;
    Vec3 origin;
    int team;
    int health;
    bool alive;
    bool dormant;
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
        if (!entity_list || *entity_list == 0) return out;

        auto local_pawn = mem.read<uintptr_t>(base + offsets::g_client.dwLocalPlayerPawn);
        if (!local_pawn || *local_pawn == 0) return out;

        auto local_node = mem.read<uintptr_t>(*local_pawn + offsets::g_client.m_pGameSceneNode);
        if (!local_node || *local_node == 0) return out;
        auto local_origin = mem.read<Vec3>(*local_node + offsets::g_client.m_vecAbsOrigin);
        if (!local_origin) return out;

        auto local_team = mem.read<int>(*local_pawn + offsets::g_client.m_iTeamNum);
        if (!local_team) return out;

        auto list_ptr = mem.read<uintptr_t>(*entity_list);
        if (!list_ptr || *list_ptr == 0) return out;

        for (int i = 0; i < cfg.max_entities; ++i) {
            uintptr_t entry = *list_ptr + i * offsets::g_client.entity_stride;
            auto pawn_ptr = mem.read<uintptr_t>(entry + offsets::g_client.entity_ptr_offset);
            if (!pawn_ptr || *pawn_ptr == 0) continue;

            auto dormant = mem.read<bool>(*pawn_ptr + offsets::g_client.m_bDormant);
            if (!dormant || *dormant) continue;

            auto life_state = mem.read<int>(*pawn_ptr + offsets::g_client.m_lifeState);
            if (!life_state || *life_state != 0) continue;

            auto team = mem.read<int>(*pawn_ptr + offsets::g_client.m_iTeamNum);
            if (!team) continue;
            if (cfg.team_only && *team == *local_team) continue;

            auto health = mem.read<int>(*pawn_ptr + offsets::g_client.m_iHealth);
            if (!health || *health <= 0 || *health > 100) continue;

            auto node = mem.read<uintptr_t>(*pawn_ptr + offsets::g_client.m_pGameSceneNode);
            if (!node || *node == 0) continue;
            auto origin = mem.read<Vec3>(*node + offsets::g_client.m_vecAbsOrigin);
            if (!origin) continue;

            if (!std::isfinite(origin->x) || !std::isfinite(origin->y) || !std::isfinite(origin->z)) continue;
            if (std::fabs(origin->x) > 20000.0f || std::fabs(origin->y) > 20000.0f) continue;

            out.push_back({ *pawn_ptr, *origin, *team, *health, true, false });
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