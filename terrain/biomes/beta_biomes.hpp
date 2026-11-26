#pragma once

#include <cstdint>

#include "biome_t.hpp"

/**
 * beta 1.6.6 biome selection, ported from WorldChunkManager + BiomeGenBase.
 *
 * Beta does NOT use the 1.7 GenLayer stack: it samples three NoiseGeneratorOctaves2 fields
 * (temperature x9871, humidity x39811, detail x543321 - all already built by
 * Generator::setupNoiseStack) and feeds them through BiomeGenBase.getBiomeFromLookup().
 *
 * The lookup is quantised: getBiomeFromLookup does (int)(t*63), (int)(h*63) and indexes a 64x64
 * table that was itself filled with getBiome(x/63, y/63), so the thresholds are evaluated on the
 * 1/63 grid, not on the raw doubles.
 */
namespace beta_biomes {

/// The biome fields of beta's BiomeGenBase that affect world generation.
struct def {
    biome_t id;
    const char *name;
    bool    snow;          ///< BiomeGenBase.enableSnow (drives snow layer + ice)
    bool    sand;          ///< desert/iceDesert: top and filler are both sand
    int     tree_const;    ///< forest/rainforest/taiga +5, seasonalForest +2, desert/tundra/plains -20
    int     tree_mode;     ///< 0 = none (base count only), 1 = += var13 + tree_const, 2 = -= 20
    int     flowers;       ///< var27 - yellow flowers
    int     grass;         ///< var28 - tall grass patches
    int     dead_bush;     ///< 2 in desert
    int     cacti;         ///< 10 in desert
};

constexpr def DEFS[] = {
    {beta_rainforest,      "Rainforest",      false, false,  5, 1, 0, 10, 0, 0},
    {beta_swampland,       "Swampland",       false, false,  0, 0, 0,  0, 0, 0},
    {beta_seasonal_forest, "Seasonal Forest", false, false,  2, 1, 4,  2, 0, 0},
    {beta_forest,          "Forest",          false, false,  5, 1, 2,  2, 0, 0},
    {beta_savanna,         "Savanna",         false, false,  0, 0, 0,  0, 0, 0},
    {beta_shrubland,       "Shrubland",       false, false,  0, 0, 0,  0, 0, 0},
    {beta_taiga,           "Taiga",           true,  false,  5, 1, 2,  1, 0, 0},
    {beta_desert,          "Desert",          false, true,  20, 2, 0,  0, 2, 10},
    {beta_plains,          "Plains",          false, false, 20, 2, 3, 10, 0, 0},
    {beta_tundra,          "Tundra",          true,  false, 20, 2, 0,  0, 0, 0},
};

inline const def &get(biome_t id) {
    for (const def &d: DEFS) if (d.id == id) return d;
    return DEFS[0];
}

inline bool is_beta_biome(biome_t id) { return id >= beta_rainforest && id <= beta_tundra; }

/**
 * Maps a beta biome onto the modern id that most closely matches it.
 *
 * Needed because every bitmask in the generator (Generator::SPAWN_BIOMES, structure placement,
 * stronghold/village biome checks...) is a u64 that can only address ids 0..63, while the beta
 * biomes live at 200..209.  Without this the spawn search can never succeed and the game hangs
 * inside locateBiome().
 */
inline biome_t canonical(biome_t id) {
    switch (id) {
        case beta_rainforest:      return biome_t::jungle;
        case beta_swampland:       return biome_t::swampland;
        case beta_seasonal_forest: return biome_t::forest;
        case beta_forest:          return biome_t::forest;
        case beta_savanna:         return biome_t::savanna;
        case beta_shrubland:       return biome_t::plains;
        case beta_taiga:           return biome_t::taiga;
        case beta_desert:          return biome_t::desert;
        case beta_plains:          return biome_t::plains;
        case beta_tundra:          return biome_t::ice_plains;
        default:                   return id;
    }
}

/// BiomeGenBase.getBiome(float temperature, float humidity), verbatim.
inline biome_t select(double temperature, double humidity) {
    const float t = static_cast<float>(temperature);
    const float h = static_cast<float>(humidity);
    const float hh = h * t;

    if (t < 0.1F) return beta_tundra;
    if (hh < 0.2F) {
        if (t < 0.5F) return beta_tundra;
        if (t < 0.95F) return beta_savanna;
        return beta_desert;
    }
    if (hh > 0.5F && t < 0.7F) return beta_swampland;
    if (t < 0.5F) return beta_taiga;
    if (t < 0.97F) {
        if (hh < 0.35F) return beta_shrubland;
        return beta_forest;
    }
    if (hh < 0.45F) return beta_plains;
    if (hh < 0.9F) return beta_seasonal_forest;
    return beta_rainforest;
}

/// getBiomeFromLookup(): the 1/63 quantisation is part of the algorithm, not an optimisation.
inline biome_t from_lookup(double temperature, double humidity) {
    const int ti = static_cast<int>(temperature * 63.0);
    const int hi = static_cast<int>(humidity * 63.0);
    return select(ti / 63.0, hi / 63.0);
}

} // namespace beta_biomes
