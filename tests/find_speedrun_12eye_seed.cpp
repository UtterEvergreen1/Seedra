// =====================================================================================
//  find_speedrun_12eye_seed.cpp
//
//  Set-seed Any% (Legacy Console Edition, Xbox One, pre-Aquatic / Elytra) speedrun seed
//  filter.
//
//  Strat:
//      * Spawn right next to a stronghold.
//      * Loot the stronghold "altar" chest (the Chest-Corridor chest) for an Iron Sword +
//        Ender Pearl.
//      * Jump in the already-complete 12-eye end portal.
//
//  Input: a file of pre-filtered 12-eye seeds, one per line:
//      seed  shChunkX  shChunkZ  portalX  portalY  portalZ
//  "Sister" seeds (same lower 48 bits -> same stronghold layout, same stronghold chunk and
//  same portal position) are expected to be on consecutive lines.
//
//  Per seed:
//      1. Stronghold layout (once per sister group, it only depends on the lower 48 bits).
//         If no altar chest is within MAX_HULL_XZ of the portal, the WHOLE sister group is
//         skipped (the layout is identical for all of them).
//      2. Spawn must be close to the portal, and spawn/chest/portal must fit in the hull.
//      3. The altar chest must contain BOTH an Ender Pearl and an Iron Sword (rolled with
//         cave-accurate stone-brick RNG).
//      4. A voxel world (terrain + caves + ravines + the actual stronghold blocks) is built
//         and a TIME-based A* (milliseconds) finds the fastest route
//              spawn -> standing next to the altar chest -> into the end portal.
//
//  Time model (all costs in milliseconds, Java/LCE physics):
//      * Sprinting on flat ground : 5.612 blocks/s  (~178 ms/block, diagonal x sqrt(2)).
//      * Jumping up a 1-block step: + jump overhead.
//      * Falling                  : simulated per tick (v = (v - 0.08) * 0.98), so long falls
//                                   are much faster per block than walking. Horizontal
//                                   movement overlaps the fall. Falls that would deal too much
//                                   damage are rejected unless landing in water / the portal.
//      * Water (pre-Aquatic)      : no swimming mechanic -> slow wading/bobbing in every
//                                   direction.
//      * Breaking by hand         : real hand break time (hardness * 1.5 s, or * 5 s if the
//                                   block needs a tool) + the 5-tick break cooldown.
//                                   Pickaxe-only blocks are impassable (no pickaxe).
//      * Ladders/vines, doors, cobwebs (fast with the sword on the 2nd leg), pillaring.
//      * Lava is impassable.
//
//  Output:
//      * Every passing seed is appended (as found) to out_file:
//            seed altarX altarY altarZ portalX portalY portalZ totalSec toAltarSec
//            toPortalSec spawnDist spawnX spawnY spawnZ
//      * The same rows sorted by total time are written to out_file + ".sorted".
//      * The A* route of every passing seed (merged into segments, with cumulative time and
//        every block broken / door opened) is appended to out_file + ".paths", and printed
//        for the top_n seeds.
//      * The best top_n are printed.
//
//  Usage:
//      EXE_SpeedrunSeed [seed_file] [max_seeds_to_scan] [max_spawn_distance] [top_n]
//                       [out_file] [threads]
//
//  Defaults:
//      seed_file          = /home/daniel/Desktop/seed-finding/xbox_small.txt
//      max_seeds_to_scan  = -1    (all)
//      max_spawn_distance = 256   (blocks, horizontal, spawn <-> portal)
//      top_n              = 20
//      out_file           = speedrun_seeds_small.txt
//      threads            = hardware concurrency
// =====================================================================================

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "common/AreaRange.hpp"
#include "common/Pos2DTemplate.hpp"
#include "common/Pos3DTemplate.hpp"
#include "common/timer.hpp"

#include "terrain/World.hpp"
#include "terrain/generator.hpp"

#include "structures/gen/stronghold/stronghold.hpp"
#include "structures/placement/stronghold.hpp"

#include "loot/Tables.hpp"
#include "loot/enchants/enchantController.hpp"

#include "lce/blocks/blockID.hpp"
#include "lce/blocks/blockProperties.hpp"
#include "lce/items/itemsInit.hpp"

using namespace lce::blocks;

// -------------------------------------------------------------------------------------
//  Tunable constants
// -------------------------------------------------------------------------------------

namespace cfg {
    // ---- Movement times (milliseconds) ------------------------------------------------
    constexpr int SPRINT_MS = 178;          // 1000 / 5.612 blocks/s
    constexpr int SPRINT_DIAG_MS = 252;     // SPRINT_MS * sqrt(2), rounded up
    constexpr int STEP_UP_EXTRA_MS = 150;   // overhead of jumping up a 1-block step
    constexpr int PILLAR_MS = 550;          // jump + place a block under yourself
    constexpr bool ALLOW_PILLAR = false;    // off: needs blocks in the inventory (not guaranteed)

    // Sprint-jump across gaps: landing up to MAX_JUMP_GAP + 1 blocks away on the same level
    // (or lower, after falling). Needs open space for the jump arc (feet, head, head + 1).
    constexpr int MAX_JUMP_GAP = 4;
    constexpr int JUMP_EXTRA_MS = 100;

    // Pre-Aquatic water: no swimming, only slow wading / bobbing.
    constexpr int WATER_HORIZ_MS = 500;     // ~2 blocks/s
    constexpr int WATER_HORIZ_DIAG_MS = 707;
    constexpr int WATER_UP_MS = 500;        // holding jump
    constexpr int WATER_DOWN_MS = 600;      // sinking (no diving)

    constexpr int CLIMB_UP_MS = 425;        // ladder/vine ~2.35 blocks/s
    constexpr int CLIMB_DOWN_MS = 333;      // ladder/vine ~3 blocks/s

    constexpr int DOOR_MS = 250;            // open a wooden door / press iron door button
    constexpr int COBWEB_HAND_MS = 4000;    // wading through a cobweb without a sword
    constexpr int COBWEB_SWORD_MS = 400;    // sword breaks a cobweb (hardness 4 / 15 * 1.5)
    constexpr int BREAK_COOLDOWN_MS = 250;  // 5-tick delay after each broken block

    // Falls: damage = h - 3 HP, player has 20 HP. Falls into water / the portal are safe.
    constexpr int MAX_SAFE_FALL = 19;       // 16 damage -> 2 hearts left

    // ---- Search box ------------------------------------------------------------------
    constexpr int BOX_MARGIN_XZ = 24;
    constexpr int BOX_MARGIN_Y = 10;
    constexpr int Y_MIN = 1;
    constexpr int Y_MAX = 250;

    // Max horizontal extent of chest+portal (and spawn+chest+portal) for the strat.
    constexpr int MAX_HULL_XZ = 200;

    constexpr int INF = INT_MAX / 4;
    constexpr i64 MASK48 = (1LL << 48) - 1;
} // namespace cfg

// -------------------------------------------------------------------------------------
//  Fall time table: ms to fall h blocks starting from rest (Java entity gravity).
// -------------------------------------------------------------------------------------

static const std::array<int, 260> FALL_MS = [] {
    std::array<int, 260> t{};
    double v = 0.0, dist = 0.0;
    int ticks = 0;
    for (size_t h = 0; h < t.size(); ++h) {
        while (dist < static_cast<double>(h)) {
            v = (v - 0.08) * 0.98;
            dist -= v;
            ++ticks;
        }
        t[h] = ticks * 50;
    }
    return t;
}();

static int fallMs(int h) {
    if (h <= 0) return 0;
    if (h >= static_cast<int>(FALL_MS.size())) return FALL_MS.back();
    return FALL_MS[h];
}

// -------------------------------------------------------------------------------------
//  Block classification
// -------------------------------------------------------------------------------------

// Hand break time in ms (hardness * 1.5 s if harvestable by hand, * 5 s otherwise), or -1
// if the block is not viable without a pickaxe.
static int handBreakMs(const u16 id) {
    switch (id) {
        case DIRT_ID:            // incl. coarse dirt / podzol variants
        case SAND_ID:
        case SOUL_SAND_ID:       return 750;
        case GRASS_ID:
        case FARMLAND_ID:
        case GRAVEL_ID:
        case CLAY_BLOCK_ID:
        case MYCELIUM_ID:        return 900;
        case GRASS_PATH_ID:      return 975;
        case SNOW_BLOCK_ID:      return 1000; // needs a shovel to drop -> * 5
        case OAK_LEAVES_ID:
        case ACACIA_LEAVES_ID:   return 300;
        case OAK_WOOD_ID:
        case ACACIA_WOOD_ID:
        case OAK_WOOD_PLANK_ID:  return 3000;
        default:                 return -1;
    }
}

static bool isDoor(const u16 id) {
    return id == OAK_DOOR_BLOCK_ID || id == IRON_DOOR_BLOCK_ID || id == SPRUCE_DOOR_BLOCK_ID ||
           id == BIRCH_DOOR_BLOCK_ID || id == JUNGLE_DOOR_BLOCK_ID || id == ACACIA_DOOR_BLOCK_ID ||
           id == DARK_OAK_DOOR_BLOCK_ID;
}

static bool isClimbable(const u16 id) { return id == LADDER_ID || id == VINES_ID; }

// Can the player's body occupy this cell without breaking anything?
static bool isPassable(const u16 id) {
    if (isLavaMaterial(id)) return false;
    if (id == COBWEB_ID || isDoor(id)) return true;
    return !isSolidBlock(id);
}

// Can the player stand on top of this block?
static bool isStandable(const u16 id) {
    if (isDoor(id)) return false;
    return isSolidBlock(id) && !isLavaMaterial(id);
}

// Extra time to make a cell occupiable by the body (feet or head), cfg::INF if impossible.
static int clearMs(const u16 id, const bool hasSword) {
    if (isLavaMaterial(id)) return cfg::INF;
    if (id == COBWEB_ID) return hasSword ? cfg::COBWEB_SWORD_MS + cfg::BREAK_COOLDOWN_MS : cfg::COBWEB_HAND_MS;
    if (isDoor(id)) return cfg::DOOR_MS / 2; // both door halves -> one DOOR_MS
    if (!isSolidBlock(id)) return 0;
    const int b = handBreakMs(id);
    return b < 0 ? cfg::INF : b + cfg::BREAK_COOLDOWN_MS;
}

// -------------------------------------------------------------------------------------
//  Voxel grid: a block-id snapshot of a bounding box (avoids per-step hash lookups).
// -------------------------------------------------------------------------------------

class VoxelGrid {
public:
    VoxelGrid(World& world, const Pos3D& lo, const Pos3D& hi) : m_lo(lo), m_hi(hi) {
        m_sx = hi.x - lo.x + 1;
        m_sy = hi.y - lo.y + 1;
        m_sz = hi.z - lo.z + 1;
        m_ids.assign(cellCount(), BEDROCK_ID);
        for (int cx = lo.x >> 4; cx <= (hi.x >> 4); ++cx) {
            for (int cz = lo.z >> 4; cz <= (hi.z >> 4); ++cz) {
                const ChunkPrimer* chunk = world.getChunk({cx, cz});
                if (chunk == nullptr) continue;
                const int x0 = std::max(lo.x, cx << 4), x1 = std::min(hi.x, (cx << 4) + 15);
                const int z0 = std::max(lo.z, cz << 4), z1 = std::min(hi.z, (cz << 4) + 15);
                for (int x = x0; x <= x1; ++x)
                    for (int z = z0; z <= z1; ++z)
                        for (int y = lo.y; y <= hi.y; ++y)
                            m_ids[index(x, y, z)] = chunk->getBlockId(x & 15, y, z & 15);
            }
        }
    }

    bool inBounds(int x, int y, int z) const {
        return x >= m_lo.x && x <= m_hi.x && y >= m_lo.y && y <= m_hi.y && z >= m_lo.z && z <= m_hi.z;
    }
    bool inBounds(const Pos3D& p) const { return inBounds(p.x, p.y, p.z); }

    // y is the fastest-varying axis (falls / columns are contiguous).
    size_t index(int x, int y, int z) const {
        return (static_cast<size_t>(x - m_lo.x) * m_sz + static_cast<size_t>(z - m_lo.z)) * m_sy +
               static_cast<size_t>(y - m_lo.y);
    }
    size_t index(const Pos3D& p) const { return index(p.x, p.y, p.z); }

    Pos3D pos(size_t i) const {
        const int y = static_cast<int>(i % m_sy);
        i /= m_sy;
        const int z = static_cast<int>(i % m_sz);
        const int x = static_cast<int>(i / m_sz);
        return {x + m_lo.x, y + m_lo.y, z + m_lo.z};
    }

    size_t cellCount() const { return static_cast<size_t>(m_sx) * m_sy * m_sz; }

    // Out-of-box is treated as bedrock (impassable).
    u16 id(int x, int y, int z) const { return inBounds(x, y, z) ? m_ids[index(x, y, z)] : BEDROCK_ID; }
    u16 id(const Pos3D& p) const { return id(p.x, p.y, p.z); }

private:
    Pos3D m_lo, m_hi;
    int m_sx = 0, m_sy = 0, m_sz = 0;
    std::vector<u16> m_ids;
};

// -------------------------------------------------------------------------------------
//  Time-based A*
//
//  A state is the player's FEET cell; the head occupies the cell above. States are always
//  "supported" (standing on a block, in water, on a ladder/vine, in a cobweb, or in the
//  portal). Broken blocks are not tracked (a cell is cleared when its cost is paid).
// -------------------------------------------------------------------------------------

struct Goal {
    enum Kind { NEAR_CHEST, IN_PORTAL } kind;
    Pos3D target; // chest block, or portal centre block
};

static bool isSupported(const VoxelGrid& g, const Pos3D& p) {
    const u16 here = g.id(p);
    if (isWaterMaterial(here) || isClimbable(here) || here == COBWEB_ID || here == END_PORTAL_ID) return true;
    return isStandable(g.id(p.x, p.y - 1, p.z));
}

// A cell whose stopping fall takes no damage.
static bool isSoftLanding(const u16 id) {
    return isWaterMaterial(id) || id == COBWEB_ID || id == END_PORTAL_ID || isClimbable(id);
}

// From an (unsupported or supported) position, fall straight down until supported.
// Returns false if the fall ends in lava / out of the box / is too damaging.
static bool resolveFall(const VoxelGrid& g, Pos3D from, Pos3D& landing, int& height) {
    Pos3D cur = from;
    while (!isSupported(g, cur)) {
        const Pos3D below{cur.x, cur.y - 1, cur.z};
        if (!g.inBounds(below) || !isPassable(g.id(below))) return false; // lava or edge
        cur = below;
    }
    height = from.y - cur.y;
    if (height > cfg::MAX_SAFE_FALL && !isSoftLanding(g.id(cur))) return false;
    landing = cur;
    return true;
}

static bool isGoal(const VoxelGrid& g, const Goal& goal, const Pos3D& p) {
    if (goal.kind == Goal::IN_PORTAL) return g.id(p) == END_PORTAL_ID;
    const Pos3D& c = goal.target;
    if (p == c) return false;
    return std::abs(p.x - c.x) <= 1 && std::abs(p.z - c.z) <= 1 && p.y >= c.y - 1 && p.y <= c.y + 1;
}

// Admissible + consistent lower bound (ms) on time to reach the goal region.
static int heuristic(const Goal& goal, const Pos3D& p) {
    const int dx = std::max(0, std::abs(p.x - goal.target.x) - 1);
    const int dz = std::max(0, std::abs(p.z - goal.target.z) - 1);
    const int goalMinY = goal.kind == Goal::NEAR_CHEST ? goal.target.y - 1 : goal.target.y;
    const int up = std::max(0, goalMinY - p.y);
    const double horiz = std::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dz) * dz);
    return static_cast<int>(horiz * cfg::SPRINT_MS) + up * cfg::STEP_UP_EXTRA_MS;
}

// How a state was reached (for path output).
enum class Move : u8 { START, WALK, FALL, STEP_UP, JUMP, DIG_DOWN, WATER_UP, WATER_DOWN, CLIMB_UP, CLIMB_DOWN, PILLAR };

static const char* moveName(const Move m) {
    switch (m) {
        case Move::START:      return "start";
        case Move::WALK:       return "walk";
        case Move::FALL:       return "drop";
        case Move::STEP_UP:    return "step up";
        case Move::JUMP:       return "sprint-jump gap";
        case Move::DIG_DOWN:   return "dig down";
        case Move::WATER_UP:   return "water up";
        case Move::WATER_DOWN: return "water down";
        case Move::CLIMB_UP:   return "climb up";
        case Move::CLIMB_DOWN: return "climb down";
        case Move::PILLAR:     return "pillar up";
    }
    return "?";
}

static std::string blockName(const u16 id) {
    switch (id) {
        case DIRT_ID:           return "dirt";
        case SAND_ID:           return "sand";
        case SOUL_SAND_ID:      return "soul_sand";
        case GRASS_ID:          return "grass";
        case FARMLAND_ID:       return "farmland";
        case GRAVEL_ID:         return "gravel";
        case CLAY_BLOCK_ID:     return "clay";
        case MYCELIUM_ID:       return "mycelium";
        case GRASS_PATH_ID:     return "grass_path";
        case SNOW_BLOCK_ID:     return "snow_block";
        case OAK_LEAVES_ID:
        case ACACIA_LEAVES_ID:  return "leaves";
        case OAK_WOOD_ID:
        case ACACIA_WOOD_ID:    return "log";
        case OAK_WOOD_PLANK_ID: return "planks";
        case COBWEB_ID:         return "cobweb";
        case IRON_DOOR_BLOCK_ID: return "iron_door";
        default:                return isDoor(id) ? "door" : "id" + std::to_string(id);
    }
}

struct PathStep {
    Pos3D pos;      // feet position after the move
    Move move;
    int ms;         // cumulative time when this position is reached
    std::string note; // blocks broken / doors / cobwebs on this move
};

struct PathResult {
    int ms = cfg::INF;
    Pos3D end{};
    std::vector<PathStep> steps;
};

// Describe what the body had to get through on the move prev -> cur.
static std::string annotateMove(const VoxelGrid& g, const Pos3D& prev, const Pos3D& cur, const Move m) {
    std::vector<Pos3D> cells;
    switch (m) {
        case Move::WALK:
        case Move::FALL: {
            const Pos3D t{cur.x, prev.y, cur.z}; // horizontal step target before falling
            cells = {t, {t.x, t.y + 1, t.z}};
            break;
        }
        case Move::STEP_UP:
            cells = {{prev.x, prev.y + 2, prev.z}, cur, {cur.x, cur.y + 1, cur.z}};
            break;
        case Move::DIG_DOWN:
            cells = {{prev.x, prev.y - 1, prev.z}};
            break;
        case Move::WATER_UP:
        case Move::CLIMB_UP:
        case Move::PILLAR:
            cells = {{prev.x, prev.y + 2, prev.z}};
            break;
        default:
            break;
    }
    std::string note;
    for (const Pos3D& c : cells) {
        const u16 id = g.id(c);
        std::string what;
        if (id == COBWEB_ID) what = "cobweb";
        else if (isDoor(id)) what = "open " + blockName(id);
        else if (isSolidBlock(id) && !isLavaMaterial(id)) what = "break " + blockName(id);
        if (what.empty()) continue;
        if (!note.empty()) note += ", ";
        note += what + " @(" + std::to_string(c.x) + "," + std::to_string(c.y) + "," + std::to_string(c.z) + ")";
    }
    return note;
}

static PathResult aStar(const VoxelGrid& g, Pos3D start, const Goal& goal, const bool hasSword) {
    PathResult res;
    if (!g.inBounds(start)) return res;
    int startFall = 0;
    if (!resolveFall(g, start, start, startFall)) return res;

    const Pos3D requestedStart = start;
    std::vector<int> gScore(g.cellCount(), cfg::INF);
    std::vector<u32> parent(g.cellCount(), UINT32_MAX);
    std::vector<Move> moveOf(g.cellCount(), Move::START);
    using QE = std::pair<int, u32>; // (f, cell index)
    std::priority_queue<QE, std::vector<QE>, std::greater<>> open;

    const int startCost = fallMs(startFall);
    gScore[g.index(start)] = startCost;
    open.emplace(startCost + heuristic(goal, start), static_cast<u32>(g.index(start)));

    u32 ci = 0; // current cell (parent of relaxed neighbours)
    auto relax = [&](const Pos3D& np, const int cost, const Move m) {
        const size_t ni = g.index(np);
        if (cost < gScore[ni]) {
            gScore[ni] = cost;
            parent[ni] = ci;
            moveOf[ni] = m;
            open.emplace(cost + heuristic(goal, np), static_cast<u32>(ni));
        }
    };

    static constexpr std::array<std::array<int, 2>, 8> kDirs = {{
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};

    while (!open.empty()) {
        const auto [f, idx] = open.top();
        open.pop();
        ci = idx;
        const Pos3D s = g.pos(ci);
        const int curG = gScore[ci];
        if (f - heuristic(goal, s) > curG) continue; // stale entry

        if (isGoal(g, goal, s)) {
            res.ms = curG;
            res.end = s;
            // Reconstruct the path (goal -> start, then reverse).
            for (u32 i = ci; i != UINT32_MAX; i = parent[i])
                res.steps.push_back({g.pos(i), moveOf[i], gScore[i], {}});
            std::reverse(res.steps.begin(), res.steps.end());
            if (res.steps.front().pos != requestedStart)
                res.steps.front().note = "fell from (" + std::to_string(requestedStart.x) + "," +
                                         std::to_string(requestedStart.y) + "," +
                                         std::to_string(requestedStart.z) + ")";
            for (size_t i = 1; i < res.steps.size(); ++i)
                res.steps[i].note = annotateMove(g, res.steps[i - 1].pos, res.steps[i].pos, res.steps[i].move);
            return res;
        }
        if (g.id(s) == END_PORTAL_ID) continue; // entering the portal ends movement

        const u16 hereId = g.id(s);
        const bool inWater = isWaterMaterial(hereId);
        const int aboveHeadClear = clearMs(g.id(s.x, s.y + 2, s.z), hasSword);

        // --- Horizontal moves (walk / wade / walk off an edge and fall) ----------------
        for (size_t d = 0; d < kDirs.size(); ++d) {
            const int dx = kDirs[d][0], dz = kDirs[d][1];
            const bool diag = d >= 4;
            const Pos3D t{s.x + dx, s.y, s.z + dz};
            if (!g.inBounds(t) || !g.inBounds(t.x, t.y + 1, t.z)) continue;

            int c;
            if (diag) {
                // No digging or corner cutting on diagonals: both orthogonal neighbours and
                // the target must already be open for the full body.
                auto open2 = [&](int x, int z) {
                    return clearMs(g.id(x, s.y, z), hasSword) == 0 && clearMs(g.id(x, s.y + 1, z), hasSword) == 0;
                };
                if (!open2(t.x, t.z) || !open2(s.x + dx, s.z) || !open2(s.x, s.z + dz)) continue;
                c = 0;
            } else {
                const int cf = clearMs(g.id(t), hasSword);
                const int ch = clearMs(g.id(t.x, t.y + 1, t.z), hasSword);
                if (cf >= cfg::INF || ch >= cfg::INF) continue;
                c = cf + ch;
            }

            const int step = inWater ? (diag ? cfg::WATER_HORIZ_DIAG_MS : cfg::WATER_HORIZ_MS)
                                     : (diag ? cfg::SPRINT_DIAG_MS : cfg::SPRINT_MS);
            Pos3D land;
            int h = 0;
            if (!resolveFall(g, t, land, h)) continue;
            // Horizontal motion overlaps the fall.
            relax(land, curG + c + std::max(step, fallMs(h)), h > 0 ? Move::FALL : Move::WALK);
        }

        // --- Step up onto a 1-block ledge (also used to climb out of water) ------------
        if (aboveHeadClear < cfg::INF) {
            for (size_t d = 0; d < 4; ++d) {
                const int dx = kDirs[d][0], dz = kDirs[d][1];
                if (!isStandable(g.id(s.x + dx, s.y, s.z + dz))) continue;
                const Pos3D t{s.x + dx, s.y + 1, s.z + dz};
                if (!g.inBounds(t) || !g.inBounds(t.x, t.y + 1, t.z)) continue;
                const int cf = clearMs(g.id(t), hasSword);
                const int ch = clearMs(g.id(t.x, t.y + 1, t.z), hasSword);
                if (cf >= cfg::INF || ch >= cfg::INF) continue;
                relax(t, curG + aboveHeadClear + cf + ch + cfg::SPRINT_MS + cfg::STEP_UP_EXTRA_MS, Move::STEP_UP);
            }
        }

        // --- Sprint-jump across a gap (only from solid footing) -------------------------
        if (!inWater && !isClimbable(hereId) && hereId != COBWEB_ID && isStandable(g.id(s.x, s.y - 1, s.z)) &&
            clearMs(g.id(s.x, s.y + 2, s.z), hasSword) == 0) {
            for (size_t d = 0; d < 4; ++d) {
                const int dx = kDirs[d][0], dz = kDirs[d][1];
                // The first cell must be a real gap (otherwise it's just walking).
                if (isStandable(g.id(s.x + dx, s.y - 1, s.z + dz))) continue;
                for (int k = 1; k <= cfg::MAX_JUMP_GAP + 1; ++k) {
                    const int x = s.x + dx * k, z = s.z + dz * k;
                    // Jump arc must be open without digging.
                    bool arcOpen = true;
                    for (int yy = 0; yy <= 2 && arcOpen; ++yy)
                        arcOpen = g.inBounds(x, s.y + yy, z) && clearMs(g.id(x, s.y + yy, z), hasSword) == 0;
                    if (!arcOpen) break;
                    if (k < 2) continue; // k == 1 is covered by walking off the edge
                    const Pos3D t{x, s.y, z};
                    if (!isStandable(g.id(x, s.y - 1, z))) continue; // land on a block at the same level
                    Pos3D land;
                    int h = 0;
                    if (!resolveFall(g, t, land, h)) continue;
                    relax(land, curG + k * cfg::SPRINT_MS + cfg::JUMP_EXTRA_MS, Move::JUMP);
                    break; // nearer landing always dominates farther ones in this direction
                }
            }
        }

        // --- Dig straight down ----------------------------------------------------------
        if (!inWater) {
            const Pos3D below{s.x, s.y - 1, s.z};
            const u16 belowId = g.id(below);
            if (g.inBounds(below) && isSolidBlock(belowId)) {
                const int b = clearMs(belowId, hasSword);
                Pos3D land;
                int h = 0;
                if (b < cfg::INF && resolveFall(g, below, land, h)) {
                    relax(land, curG + b + fallMs(h + 1), Move::DIG_DOWN);
                }
            }
        }

        // --- Vertical: water, ladders, pillaring ---------------------------------------
        const Pos3D up{s.x, s.y + 1, s.z};
        if (g.inBounds(s.x, s.y + 2, s.z)) {
            if (inWater) {
                // Bob up while still in water (exiting is done via step-up / horizontal).
                if (isWaterMaterial(g.id(up)) && aboveHeadClear < cfg::INF)
                    relax(up, curG + cfg::WATER_UP_MS + aboveHeadClear, Move::WATER_UP);
            } else if (isClimbable(hereId)) {
                if (isPassable(g.id(up)) && aboveHeadClear < cfg::INF && isSupported(g, up))
                    relax(up, curG + cfg::CLIMB_UP_MS + aboveHeadClear, Move::CLIMB_UP);
            } else if (cfg::ALLOW_PILLAR && aboveHeadClear < cfg::INF && hereId != COBWEB_ID) {
                relax(up, curG + cfg::PILLAR_MS + aboveHeadClear, Move::PILLAR);
            }
        }
        if (inWater || isClimbable(hereId)) {
            const Pos3D dn{s.x, s.y - 1, s.z};
            if (g.inBounds(dn) && isPassable(g.id(dn))) {
                Pos3D land;
                int h = 0;
                if (resolveFall(g, dn, land, h))
                    relax(land, curG + (inWater ? cfg::WATER_DOWN_MS : cfg::CLIMB_DOWN_MS) + fallMs(h),
                          inWater ? Move::WATER_DOWN : Move::CLIMB_DOWN);
            }
        }
    }
    return res;
}

// Human-readable path: consecutive identical moves (same direction, nothing broken) are
// merged into one segment. `timeOffsetMs` shifts the timestamps (for the second leg).
static std::string formatPath(const std::vector<PathStep>& steps, const int timeOffsetMs) {
    auto fmtPos = [](const Pos3D& p) {
        return "(" + std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z) + ")";
    };
    auto mergeable = [](const PathStep& a, const PathStep& b, const Pos3D& aPrev) {
        if (a.move != b.move || !a.note.empty() || !b.note.empty()) return false;
        switch (a.move) {
            case Move::WALK: // same direction and level
                return a.pos.x - aPrev.x == b.pos.x - a.pos.x && a.pos.z - aPrev.z == b.pos.z - a.pos.z &&
                       a.pos.y == b.pos.y;
            case Move::WATER_UP:
            case Move::WATER_DOWN:
            case Move::CLIMB_UP:
            case Move::CLIMB_DOWN:
            case Move::PILLAR:
                return true;
            default:
                return false;
        }
    };

    std::string out;
    char buf[64];
    if (steps.empty()) return out;
    std::snprintf(buf, sizeof(buf), "    [%7.2fs] ", (timeOffsetMs + steps[0].ms) / 1000.0);
    out += buf;
    out += "start at " + fmtPos(steps[0].pos);
    if (!steps[0].note.empty()) out += "  (" + steps[0].note + ")";
    out += "\n";

    size_t i = 1;
    while (i < steps.size()) {
        const Pos3D from = steps[i - 1].pos;
        size_t j = i;
        while (j + 1 < steps.size() && mergeable(steps[j], steps[j + 1], steps[j - 1].pos)) ++j;
        const PathStep& last = steps[j];
        const PathStep& first = steps[i];

        std::snprintf(buf, sizeof(buf), "    [%7.2fs] %-15s ", (timeOffsetMs + last.ms) / 1000.0, moveName(first.move));
        out += buf;
        out += fmtPos(from) + " -> " + fmtPos(last.pos);
        const int n = static_cast<int>(j - i + 1);
        if (first.move == Move::FALL || first.move == Move::DIG_DOWN)
            out += "  (fall " + std::to_string(from.y - last.pos.y) + ")";
        else if (first.move == Move::JUMP)
            out += "  (" + std::to_string(std::max(std::abs(last.pos.x - from.x), std::abs(last.pos.z - from.z))) +
                   " blocks)";
        else if (n > 1)
            out += "  (" + std::to_string(n) + " blocks)";
        if (!first.note.empty()) out += "  [" + first.note + "]";
        out += "\n";
        i = j + 1;
    }
    return out;
}

// -------------------------------------------------------------------------------------
//  Helpers
// -------------------------------------------------------------------------------------

static bool chestHasPearlAndSword(const loot::Container27& chest) {
    bool pearl = false, sword = false;
    const size_t slots = chest.slotCount();
    for (size_t i = 0; i < slots; ++i) {
        const lce::ItemState it = chest.getSlotAt(static_cast<i32>(i));
        if (it.getCount() <= 0) continue;
        if (it.getID() == lce::items::ENDER_PEARL.getID()) pearl = true;
        if (it.getID() == lce::items::IRON_SWORD.getID()) sword = true;
    }
    return pearl && sword;
}

struct Hull {
    int minX = INT_MAX, maxX = INT_MIN, minZ = INT_MAX, maxZ = INT_MIN;
    void add(int x, int z) {
        minX = std::min(minX, x); maxX = std::max(maxX, x);
        minZ = std::min(minZ, z); maxZ = std::max(maxZ, z);
    }
    bool fits(int maxSize) const { return (maxX - minX) <= maxSize && (maxZ - minZ) <= maxSize; }
};

// -------------------------------------------------------------------------------------
//  Data rows, results, stats
// -------------------------------------------------------------------------------------

struct SeedRow {
    i64 seed = 0;
    int shChunkX = 0, shChunkZ = 0;
    int portalX = 0, portalY = 0, portalZ = 0;

    bool sameGroup(const SeedRow& o) const {
        return (seed & cfg::MASK48) == (o.seed & cfg::MASK48) && shChunkX == o.shChunkX &&
               shChunkZ == o.shChunkZ && portalX == o.portalX && portalY == o.portalY &&
               portalZ == o.portalZ;
    }
};

struct SeedResult {
    i64 seed = 0;
    int spawnDist = 0;
    int totalMs = 0, toAltarMs = 0, toPortalMs = 0;
    Pos3D spawn{}, altar{}, portal{};
    std::string path; // formatted A* route (both legs)
};

struct Stats {
    std::atomic<long> scanned{0}, passed{0}, groups{0};
    std::atomic<long> badRow{0}, wrongStronghold{0}, noLayout{0}, notTwelve{0};
    std::atomic<long> hullTooBigGroup{0}, sistersSkipped{0};
    std::atomic<long> spawnFar{0}, spawnHull{0}, noLoot{0}, noPathAltar{0}, noPathPortal{0};
    // Accumulated wall time per stage (ns, summed over threads).
    std::atomic<long long> tSeed{0}, tSpawn{0}, tLoot{0}, tWorld{0}, tAStar{0};
};

class StageTimer {
public:
    explicit StageTimer(std::atomic<long long>& acc) : m_acc(acc), m_t0(std::chrono::steady_clock::now()) {}
    ~StageTimer() {
        m_acc += std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - m_t0).count();
    }
private:
    std::atomic<long long>& m_acc;
    std::chrono::steady_clock::time_point m_t0;
};
static Stats g_stats;

// -------------------------------------------------------------------------------------
//  Thread-safe grouped reader: returns consecutive sister rows as one group.
// -------------------------------------------------------------------------------------

class GroupReader {
public:
    GroupReader(std::ifstream& in, long maxRows) : m_in(in), m_maxRows(maxRows) {}

    bool next(std::vector<SeedRow>& group) {
        std::lock_guard lock(m_mtx);
        group.clear();
        if (!m_hasPending && !readRow(m_pending)) return false;
        m_hasPending = false;
        group.push_back(m_pending);
        SeedRow row;
        while (readRow(row)) {
            if (!row.sameGroup(group.front())) {
                m_pending = row;
                m_hasPending = true;
                break;
            }
            group.push_back(row);
        }
        return true;
    }

private:
    bool readRow(SeedRow& row) {
        std::string line;
        while (m_maxRows < 0 || m_rowsRead < m_maxRows) {
            if (!std::getline(m_in, line)) return false;
            if (line.empty()) continue;
            std::istringstream ss(line);
            if (!(ss >> row.seed >> row.shChunkX >> row.shChunkZ >> row.portalX >> row.portalY >> row.portalZ)) {
                ++g_stats.badRow;
                continue;
            }
            ++m_rowsRead;
            return true;
        }
        return false;
    }

    std::ifstream& m_in;
    std::mutex m_mtx;
    long m_maxRows;
    long m_rowsRead = 0;
    SeedRow m_pending;
    bool m_hasPending = false;
};

// -------------------------------------------------------------------------------------
//  Result sink (incremental file output)
// -------------------------------------------------------------------------------------

class ResultSink {
public:
    explicit ResultSink(const std::string& path) : m_out(path), m_paths(path + ".paths") {
        if (m_out) {
            m_out << "# seed altarX altarY altarZ portalX portalY portalZ totalSec toAltarSec "
                     "toPortalSec spawnDist spawnX spawnY spawnZ\n";
            m_out.flush();
        }
    }
    bool ok() const { return static_cast<bool>(m_out) && static_cast<bool>(m_paths); }

    void add(const SeedResult& r) {
        std::lock_guard lock(m_mtx);
        writeRow(m_out, r);
        m_out.flush();
        writePath(m_paths, r);
        m_paths.flush();
        m_results.push_back(r);
    }

    static void writeRow(std::ostream& os, const SeedResult& r) {
        char buf[64];
        os << r.seed << ' ' << r.altar.x << ' ' << r.altar.y << ' ' << r.altar.z << ' '
           << r.portal.x << ' ' << r.portal.y << ' ' << r.portal.z << ' ';
        std::snprintf(buf, sizeof(buf), "%.2f %.2f %.2f", r.totalMs / 1000.0, r.toAltarMs / 1000.0,
                      r.toPortalMs / 1000.0);
        os << buf << ' ' << r.spawnDist << ' ' << r.spawn.x << ' ' << r.spawn.y << ' ' << r.spawn.z << '\n';
    }

    static void writePath(std::ostream& os, const SeedResult& r) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "seed %lld  total %.2fs\n", static_cast<long long>(r.seed), r.totalMs / 1000.0);
        os << buf << r.path << '\n';
    }

    std::vector<SeedResult>& results() { return m_results; }

private:
    std::ofstream m_out;
    std::ofstream m_paths;
    std::mutex m_mtx;
    std::vector<SeedResult> m_results;
};

// -------------------------------------------------------------------------------------
//  Per-seed evaluation (the stronghold layout is shared across the sister group)
// -------------------------------------------------------------------------------------

struct GroupLayout {
    gen::Stronghold sg;
    Pos3D portal{};
    std::vector<int> chestIdx; // altar chests within MAX_HULL_XZ of the portal
};

// Place the stronghold blocks into every generated chunk of `range`.
static void placeStronghold(World& world, const Generator& g, gen::Stronghold& sg, const AreaRange& range) {
    for (const Pos2D cp : range) {
        if (world.getChunk(cp) == nullptr) continue;
        const BoundingBox chunkBB = BoundingBox::makeChunkBox(cp.x, cp.z);
        if (!chunkBB.intersects(sg.getStructureBB())) continue;
        RNG rng = RNG::getPopulationSeed(g.getWorldSeed(), cp.x, cp.z);
        for (int ip = 0; ip < sg.getPieceCount(); ++ip) {
            StructureComponent& piece = sg.getPiece(ip);
            if (chunkBB.intersects(piece)) build::stronghold::addComponentParts(world, rng, chunkBB, piece);
        }
    }
    // The input is pre-filtered for 12 eyes; force the portal in case the local RNG
    // (which skips mineshaft/village rolls) disagrees.
    for (int x = 4; x <= 6; ++x)
        for (int z = 9; z <= 11; ++z) {
            const Pos3D p = sg.m_portalRoomPiece->getWorldXYZ(x, 3, z);
            if (world.getChunk({p.x >> 4, p.z >> 4}) != nullptr) world.setBlockId(p, END_PORTAL_ID);
        }
}

static bool evaluateSeed(const SeedRow& row, GroupLayout& L, Generator& g, const int maxSpawnDist,
                         SeedResult& out) {
    std::optional<StageTimer> st(std::in_place, g_stats.tSeed);
    g.applyWorldSeed(row.seed);

    const auto placement = Placement::Stronghold::getWorldPositions(g);
    if (placement.empty() || (placement[0].x >> 4) != row.shChunkX || (placement[0].z >> 4) != row.shChunkZ) {
        ++g_stats.wrongStronghold;
        return false;
    }

    // --- Spawn distance ---------------------------------------------------------------
    st.emplace(g_stats.tSpawn);
    const Pos2D spawn2D = g.getSpawnBlock();
    const double sdx = spawn2D.x - L.portal.x, sdz = spawn2D.z - L.portal.z;
    const int spawnDist = static_cast<int>(std::sqrt(sdx * sdx + sdz * sdz));
    if (spawnDist > maxSpawnDist) { ++g_stats.spawnFar; return false; }

    // --- Chests that fit in the spawn/chest/portal hull -------------------------------
    std::vector<int> chests;
    for (const int ci : L.chestIdx) {
        const Pos3D a = L.sg.m_altarChestsArray[ci]->getWorldXYZ(3, 2, 3);
        Hull h;
        h.add(spawn2D.x, spawn2D.z);
        h.add(a.x, a.z);
        h.add(L.portal.x, L.portal.z);
        if (h.fits(cfg::MAX_HULL_XZ)) chests.push_back(ci);
    }
    if (chests.empty()) { ++g_stats.spawnHull; return false; }

    // --- Loot: pearl + iron sword ----------------------------------------------------
    st.emplace(g_stats.tLoot);
    std::vector<int> lootChests;
    for (const int ci : chests) {
        const loot::Container27 c = loot::getElytraAltarChestLoot<true, true, false>(
                g, *L.sg.m_altarChestsArray[ci], &L.sg, /*accurate=*/true);
        if (chestHasPearlAndSword(c)) lootChests.push_back(ci);
    }
    if (lootChests.empty()) { ++g_stats.noLoot; return false; }

    // --- Build the world covering every candidate box ---------------------------------
    Hull all;
    all.add(spawn2D.x, spawn2D.z);
    all.add(L.portal.x, L.portal.z);
    for (const int ci : lootChests) {
        const Pos3D a = L.sg.m_altarChestsArray[ci]->getWorldXYZ(3, 2, 3);
        all.add(a.x, a.z);
    }
    const AreaRange chunkRange(Pos2D{(all.minX - cfg::BOX_MARGIN_XZ) >> 4, (all.minZ - cfg::BOX_MARGIN_XZ) >> 4},
                               Pos2D{(all.maxX + cfg::BOX_MARGIN_XZ) >> 4, (all.maxZ + cfg::BOX_MARGIN_XZ) >> 4});
    st.emplace(g_stats.tWorld);
    World world(&g);
    world.createChunks(chunkRange);
    world.decorateCaves(chunkRange, /*hasWaterCaves=*/false);
    placeStronghold(world, g, L.sg, chunkRange);

    const int spawnY = std::clamp(world.getTopSolidOrLiquidBlock(spawn2D.x, spawn2D.z), cfg::Y_MIN, cfg::Y_MAX);
    const Pos3D spawnStand{spawn2D.x, spawnY, spawn2D.z};

    // --- A* per candidate chest, keep the fastest --------------------------------------
    st.emplace(g_stats.tAStar);
    bool anyAltar = false;
    int bestTotal = cfg::INF;
    for (const int ci : lootChests) {
        const Pos3D altar = L.sg.m_altarChestsArray[ci]->getWorldXYZ(3, 2, 3);
        Hull h;
        h.add(spawn2D.x, spawn2D.z);
        h.add(altar.x, altar.z);
        h.add(L.portal.x, L.portal.z);
        const int minY = std::max(cfg::Y_MIN, std::min({spawnY, altar.y, L.portal.y}) - cfg::BOX_MARGIN_Y);
        const int maxY = std::min(cfg::Y_MAX, std::max({spawnY, altar.y, L.portal.y}) + cfg::BOX_MARGIN_Y);
        const VoxelGrid grid(world, {h.minX - cfg::BOX_MARGIN_XZ, minY, h.minZ - cfg::BOX_MARGIN_XZ},
                             {h.maxX + cfg::BOX_MARGIN_XZ, maxY, h.maxZ + cfg::BOX_MARGIN_XZ});

        const PathResult leg1 = aStar(grid, spawnStand, {Goal::NEAR_CHEST, altar}, /*hasSword=*/false);
        if (leg1.ms >= cfg::INF) continue;
        anyAltar = true;
        const PathResult leg2 = aStar(grid, leg1.end, {Goal::IN_PORTAL, L.portal}, /*hasSword=*/true);
        if (leg2.ms >= cfg::INF) continue;

        if (leg1.ms + leg2.ms < bestTotal) {
            bestTotal = leg1.ms + leg2.ms;
            out.seed = row.seed;
            out.spawnDist = spawnDist;
            out.toAltarMs = leg1.ms;
            out.toPortalMs = leg2.ms;
            out.totalMs = bestTotal;
            out.spawn = spawnStand;
            out.altar = altar;
            out.portal = L.portal;
            out.path = "  spawn -> altar chest " + std::to_string(altar.x) + "," + std::to_string(altar.y) + "," +
                       std::to_string(altar.z) + ":\n" + formatPath(leg1.steps, 0) +
                       "  altar chest -> end portal (with sword):\n" + formatPath(leg2.steps, leg1.ms);
        }
    }
    if (bestTotal >= cfg::INF) {
        if (anyAltar) ++g_stats.noPathPortal;
        else ++g_stats.noPathAltar;
        return false;
    }
    return true;
}

// Build the layout once per sister group. Returns false (and accounts for every row) if
// the whole group can be skipped because of the layout alone.
static bool prepareGroup(const std::vector<SeedRow>& group, GroupLayout& L) {
    const SeedRow& r = group.front();
    const long n = static_cast<long>(group.size());

    L.sg.generate(r.seed, r.shChunkX, r.shChunkZ);
    if (L.sg.m_portalRoomPiece == nullptr || L.sg.m_altarChestArraySize <= 0) {
        g_stats.noLayout += n;
        return false;
    }
    L.portal = L.sg.m_portalRoomPiece->getWorldXYZ(5, 3, 10);
    if (L.portal != Pos3D{r.portalX, r.portalY, r.portalZ}) {
        g_stats.notTwelve += n;
        return false;
    }

    // Chest -> portal hull is identical for every sister: skip them all if none fit.
    L.chestIdx.clear();
    for (int i = 0; i < L.sg.m_altarChestArraySize; ++i) {
        const Pos3D a = L.sg.m_altarChestsArray[i]->getWorldXYZ(3, 2, 3);
        Hull h;
        h.add(a.x, a.z);
        h.add(L.portal.x, L.portal.z);
        if (h.fits(cfg::MAX_HULL_XZ)) L.chestIdx.push_back(i);
    }
    if (L.chestIdx.empty()) {
        ++g_stats.hullTooBigGroup;
        g_stats.sistersSkipped += n - 1;
        return false;
    }
    return true;
}

// Hands out individual seeds of groups that survived prepareGroup(), so a large sister
// group is spread across all threads instead of being processed by one.
class TaskQueue {
public:
    explicit TaskQueue(GroupReader& reader) : m_reader(reader) {}

    // On success: `row` is the seed to evaluate, `groupId` identifies its sister group and
    // `chestIdx` the layout-level candidate chests of that group.
    bool next(SeedRow& row, long& groupId, std::vector<int>& chestIdx) {
        std::lock_guard lock(m_mtx);
        while (m_pos >= m_group.size()) {
            if (!m_reader.next(m_group)) return false;
            ++g_stats.groups;
            g_stats.scanned += static_cast<long>(m_group.size());
            ++m_groupId;
            m_pos = 0;
            if (!prepareGroup(m_group, m_layout)) m_pos = m_group.size(); // whole group skipped
        }
        row = m_group[m_pos++];
        groupId = m_groupId;
        chestIdx = m_layout.chestIdx;
        return true;
    }

private:
    GroupReader& m_reader;
    std::mutex m_mtx;
    std::vector<SeedRow> m_group;
    size_t m_pos = 0;
    long m_groupId = -1;
    GroupLayout m_layout;
};

static void worker(TaskQueue& tasks, ResultSink& sink, const int maxSpawnDist) {
    Generator g(lce::CONSOLE::XBOX1, LCEVERSION::ELYTRA, 0, lce::WORLDSIZE::CLASSIC, lce::BIOMESCALE::LARGE);
    // Each thread owns its copy of the layout (rebuilt when the group changes) so the
    // stronghold pieces are never shared between threads.
    GroupLayout L;
    long currentGroup = -1;
    SeedRow row;
    long groupId = 0;
    std::vector<int> chestIdx;
    while (tasks.next(row, groupId, chestIdx)) {
        if (groupId != currentGroup) {
            L.sg.generate(row.seed, row.shChunkX, row.shChunkZ);
            L.portal = L.sg.m_portalRoomPiece->getWorldXYZ(5, 3, 10);
            L.chestIdx = chestIdx;
            currentGroup = groupId;
        }
        SeedResult r;
        if (evaluateSeed(row, L, g, maxSpawnDist, r)) {
            ++g_stats.passed;
            sink.add(r);
        }
    }
}

// -------------------------------------------------------------------------------------
//  main
// -------------------------------------------------------------------------------------

int main(int argc, char** argv) {
    std::string seedFile = "/home/daniel/Desktop/seed-finding/xbox_large.txt";
    long maxSeedsToScan = -1;
    int maxSpawnDist = 256;
    size_t topN = 20;
    std::string outFile = "speedrun_seeds_large.txt";
    unsigned threads = std::max(1u, std::thread::hardware_concurrency());

    if (argc > 1) seedFile = argv[1];
    if (argc > 2) maxSeedsToScan = std::stol(argv[2]);
    if (argc > 3) maxSpawnDist = std::stoi(argv[3]);
    if (argc > 4) topN = static_cast<size_t>(std::stoul(argv[4]));
    if (argc > 5) outFile = argv[5];
    if (argc > 6) threads = std::max(1u, static_cast<unsigned>(std::stoul(argv[6])));

    std::ifstream in(seedFile);
    if (!in) {
        std::cerr << "ERROR: could not open seed file: " << seedFile << "\n";
        return 1;
    }
    ResultSink sink(outFile);
    if (!sink.ok()) {
        std::cerr << "ERROR: could not open output file: " << outFile << "\n";
        return 1;
    }

    // The altar loot table can roll an enchanted book, which needs the enchant table.
    // Xbox One shares the XBOX360 elytra ordering (it does not affect pearl/sword).
    enchants::EnchantController::setup(lce::CONSOLE::XBOX360, LCEVERSION::ELYTRA);

    std::cout << "Scanning " << (maxSeedsToScan < 0 ? std::string("all") : std::to_string(maxSeedsToScan))
              << " seeds from " << seedFile << " with " << threads << " threads\n"
              << "Filters: 12-eye portal, spawn<=" << maxSpawnDist
              << " blocks from portal, altar chest has Ender Pearl + Iron Sword,\n"
              << "         fastest (time-based A*) route spawn->altar->portal.\n"
              << "Results -> " << outFile << " (sorted: " << outFile << ".sorted, routes: " << outFile
              << ".paths)\n\n";

    Timer timer;
    GroupReader reader(in, maxSeedsToScan);
    TaskQueue tasks(reader);
    std::vector<std::thread> pool;
    std::atomic<unsigned> running{threads};
    for (unsigned t = 0; t < threads; ++t) {
        pool.emplace_back([&] {
            worker(tasks, sink, maxSpawnDist);
            --running;
        });
    }

    // Progress reporting.
    while (running.load() > 0) {
        for (int i = 0; i < 50 && running.load() > 0; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "  ...scanned " << g_stats.scanned << " seeds (" << g_stats.groups << " groups, "
                  << g_stats.sistersSkipped << " sisters skipped), " << g_stats.passed << " passed ("
                  << timer.getSeconds() << "s)" << std::endl;
    }
    for (auto& th : pool) th.join();

    auto& passed = sink.results();
    std::sort(passed.begin(), passed.end(), [](const SeedResult& a, const SeedResult& b) {
        if (a.totalMs != b.totalMs) return a.totalMs < b.totalMs;
        return a.spawnDist < b.spawnDist;
    });
    {
        std::ofstream sorted(outFile + ".sorted");
        sorted << "# seed altarX altarY altarZ portalX portalY portalZ totalSec toAltarSec "
                  "toPortalSec spawnDist spawnX spawnY spawnZ\n";
        for (const auto& r : passed) ResultSink::writeRow(sorted, r);
    }

    std::cout << "\n==================== RESULTS ====================\n"
              << "Scanned " << g_stats.scanned << " seeds (" << g_stats.groups << " sister groups) in "
              << timer.getSeconds() << "s; " << passed.size() << " viable.\n"
              << "Rejections: badRow=" << g_stats.badRow << " noLayout=" << g_stats.noLayout
              << " notTwelve=" << g_stats.notTwelve << " hullTooBig(groups)=" << g_stats.hullTooBigGroup
              << " sistersSkipped=" << g_stats.sistersSkipped << " wrongStronghold=" << g_stats.wrongStronghold
              << " spawnFar=" << g_stats.spawnFar << " spawnHull=" << g_stats.spawnHull
              << " noLoot=" << g_stats.noLoot << " noPathAltar=" << g_stats.noPathAltar
              << " noPathPortal=" << g_stats.noPathPortal << "\n";
    std::printf("Thread-time per stage: seed/placement %.1fs, spawn %.1fs, loot %.1fs, world %.1fs, A* %.1fs\n\n",
                g_stats.tSeed / 1e9, g_stats.tSpawn / 1e9, g_stats.tLoot / 1e9, g_stats.tWorld / 1e9,
                g_stats.tAStar / 1e9);

    const size_t show = std::min(topN, passed.size());
    for (size_t i = 0; i < show; ++i) {
        const SeedResult& r = passed[i];
        std::printf("#%zu  seed=%lld\n     total time : %.2fs  (spawn->altar %.2fs, altar->portal %.2fs)\n"
                    "     spawn dist : %d blocks\n     spawn  @ (%d, %d, %d)\n     altar  @ (%d, %d, %d)\n"
                    "     portal @ (%d, %d, %d)\n\n",
                    i + 1, static_cast<long long>(r.seed), r.totalMs / 1000.0, r.toAltarMs / 1000.0,
                    r.toPortalMs / 1000.0, r.spawnDist, r.spawn.x, r.spawn.y, r.spawn.z, r.altar.x, r.altar.y,
                    r.altar.z, r.portal.x, r.portal.y, r.portal.z);
        std::cout << "     route (times are cumulative):\n" << r.path << "\n";
    }
    if (passed.empty())
        std::cout << "No seeds passed all filters. Try increasing max_spawn_distance or scanning more seeds.\n";
    return 0;
}
