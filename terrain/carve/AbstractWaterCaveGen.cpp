#include "AbstractWaterCaveGen.hpp"


AbstractWaterCaveGen::~AbstractWaterCaveGen() = default;


MU Pos2D AbstractWaterCaveGen::getSeedMultiplier(const Generator* g) {
    RNG rng;
    rng.setSeed(static_cast<u64>(g->getWorldSeed()));
    Pos2D seedMultiplier;
    seedMultiplier.x = rng.nextInt() / 2 * 2 + 1;
    seedMultiplier.z = rng.nextInt() / 2 * 2 + 1;
    return seedMultiplier;
}


MU void AbstractWaterCaveGen::setupRNG(const Pos2D seedMultiplier, const Pos2D chunkPos) {
    // Odd 32-bit multipliers sign-extended to 64-bit, multiplied in 64-bit
    c_u64 adjustedX = static_cast<u64>(static_cast<i64>(chunkPos.x)) * static_cast<u64>(static_cast<i64>(seedMultiplier.x));
    c_u64 adjustedZ = static_cast<u64>(static_cast<i64>(chunkPos.z)) * static_cast<u64>(static_cast<i64>(seedMultiplier.z));
    m_rng.setSeed((adjustedX + adjustedZ) ^ static_cast<u64>(m_g->getWorldSeed()));
}


MU void AbstractWaterCaveGen::setupRNG(const Generator* g, RNG& rng,
    const Pos2D seedMultiplier, const Pos2D chunkPos) {
    c_u64 adjustedX = static_cast<u64>(static_cast<i64>(chunkPos.x)) * static_cast<u64>(static_cast<i64>(seedMultiplier.x));
    c_u64 adjustedZ = static_cast<u64>(static_cast<i64>(chunkPos.z)) * static_cast<u64>(static_cast<i64>(seedMultiplier.z));
    rng.setSeed((adjustedX + adjustedZ) ^ static_cast<u64>(g->getWorldSeed()));
}


void AbstractWaterCaveGen::generateUnderwater(ChunkPrimer *primer, Pos2D target, bool accurate) {
    const Pos2D seedMultiplier = getSeedMultiplier(m_g);

    const Pos2D lower = target - CHUNK_RANGE;
    const Pos2D upper = target + CHUNK_RANGE;
    Pos2D chunkPos;
    for (chunkPos.x = lower.x; chunkPos.x <= upper.x; ++chunkPos.x) {
        for (chunkPos.z = lower.z; chunkPos.z <= upper.z; ++chunkPos.z) {
            setupRNG(seedMultiplier, chunkPos);
            addFeature(primer, chunkPos, target, accurate);
        }
    }
}


bool AbstractWaterCaveGen::canReplaceUnderwaterBlock(c_u16 blockAt) {
    switch (blockAt) {
        case lce::blocks::AIR_ID:
        case lce::blocks::STONE_ID:
        case lce::blocks::GRASS_ID:
        case lce::blocks::DIRT_ID:
        case lce::blocks::FLOWING_WATER_ID:
        case lce::blocks::STILL_WATER_ID:
        case lce::blocks::FLOWING_LAVA_ID:
        case lce::blocks::STILL_LAVA_ID:
        case lce::blocks::SAND_ID:
        case lce::blocks::GRAVEL_ID:
        case lce::blocks::SANDSTONE_ID:
        case lce::blocks::OBSIDIAN_ID:
        case lce::blocks::MYCELIUM_ID:
        case lce::blocks::STAINED_HARDENED_CLAY_ID:
        case lce::blocks::HARDENED_CLAY_ID:
        case lce::blocks::RED_SANDSTONE_ID:
            return true;
        default:
            return false;
    }
}


void AbstractWaterCaveGen::floodBlock(ChunkPrimer *chunk, c_int x, c_int y, c_int z) {
    bool flowsIntoAir = false;
    constexpr int SIDES[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (c_auto& side : SIDES) {
        c_int sideX = x + side[0];
        c_int sideZ = z + side[1];
        if (sideX < 0 || sideX > 15 || sideZ < 0 || sideZ > 15) continue;
        if (chunk->getBlockId(sideX, y, sideZ) == lce::blocks::AIR_ID) {
            chunk->setBlockId(sideX, y, sideZ, lce::blocks::FLOWING_WATER_ID);
            flowsIntoAir = true;
        }
    }
    if (!flowsIntoAir) {
        chunk->setBlockId(x, y, z, lce::blocks::STILL_WATER_ID);
    }
}
