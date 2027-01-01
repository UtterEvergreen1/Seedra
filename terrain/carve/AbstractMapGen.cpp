#include "AbstractMapGen.hpp"

#include "terrain/biomes/biome.hpp"
#include "terrain/biomes/layers.hpp"
#include "terrain/generator.hpp"


CarveBiomeSlab::CarveBiomeSlab(const Generator *g, c_int minBlockX, c_int minBlockZ, c_int width, c_int height)
    : minX(minBlockX), minZ(minBlockZ), sizeX(width), sizeZ(height) {
    if (g == nullptr || g->isBeta() || width <= 0 || height <= 0) return;

    const biome_t *srcBase = nullptr;
    int srcStride = 0;
    biome_t *tempRange = nullptr;

    // Reuse Generator's scale-1 biome cache directly when it covers the requested slab
    if (const biome_t *worldBiomes = g->getWorldBiomes(1); worldBiomes != nullptr) {
        c_int b = g->getWorldCoordinateBounds();
        if (minBlockX >= -b && minBlockX + width <= b && minBlockZ >= -b && minBlockZ + height <= b) {
            srcStride = b * 2;
            srcBase = worldBiomes + static_cast<size_t>(minBlockZ + b) * static_cast<size_t>(srcStride) +
                      static_cast<size_t>(minBlockX + b);
        }
    }

    if (srcBase == nullptr) {
        tempRange = g->getBiomeRange(1, minBlockX, minBlockZ, width, height);
        srcBase = tempRange;
        srcStride = width;
    }

    data = static_cast<u8 *>(std::malloc(static_cast<size_t>(width) * static_cast<size_t>(height)));
    if (data != nullptr) {
        // Cache-blocked transpose from Z-major biome_t into X-major u8 (matches carver X-outer / Z-inner scan order)
        constexpr int TILE = 32;
        for (int z0 = 0; z0 < height; z0 += TILE) {
            c_int z1 = std::min(z0 + TILE, height);
            for (int x0 = 0; x0 < width; x0 += TILE) {
                c_int x1 = std::min(x0 + TILE, width);
                for (int dz = z0; dz < z1; ++dz) {
                    const biome_t *row = srcBase + static_cast<size_t>(dz) * static_cast<size_t>(srcStride);
                    for (int dx = x0; dx < x1; ++dx) {
                        data[static_cast<size_t>(dx) * static_cast<size_t>(height) + static_cast<size_t>(dz)] =
                            static_cast<u8>(row[dx]);
                    }
                }
            }
        }
    }

    if (tempRange != nullptr) {
        std::free(tempRange);
    }
}


AbstractMapGen::~AbstractMapGen() = default;


bool AbstractMapGen::isOceanAt(c_double x, c_double z) const {
    c_int bx = floorInt(x);
    c_int bz = floorInt(z);
    biome_t cached;
    if (m_biomeSlab != nullptr && m_biomeSlab->tryGet(bx, bz, cached)) {
        return isOceanic(cached) != 0;
    }
    if (const biome_t *genCache = m_g->getCacheAtBlock(1, bx, bz); *genCache != biome_t::none) {
        return isOceanic(*genCache) != 0;
    }
    c_u64 key = (static_cast<u64>(static_cast<u32>(bx)) << 32) | static_cast<u64>(static_cast<u32>(bz));
    if (c_auto it = m_oceanCache.find(key); it != m_oceanCache.end()) {
        return it->second;
    }
    c_bool ocean = isOceanic(m_g->getBiomeIdAt(1, bx, bz)) != 0;
    m_oceanCache.emplace(key, ocean);
    return ocean;
}


u16 AbstractMapGen::getBiomeTopBlock(c_int worldX, c_int worldZ) const {
    biome_t cached;
    if (m_biomeSlab != nullptr && m_biomeSlab->tryGet(worldX, worldZ, cached)) {
        return Biome::getBiomeForId(cached)->m_topBlock.getID();
    }
    const Biome* biome = m_g->getBiomeAt(1, worldX, worldZ);
    return biome->m_topBlock.getID();
}


MU Pos2DTemplate<i64> AbstractMapGen::getSeedMultiplier(const Generator* g) {
    RNG rng;
    rng.setSeed(static_cast<u64>(g->getWorldSeed()));
    Pos2DTemplate<i64> seedMultiplier;
    seedMultiplier.x = rng.nextLongI();
    seedMultiplier.z = rng.nextLongI();

    return seedMultiplier;
}


MU void AbstractMapGen::setupRNG(const Pos2DTemplate<i64> seedMultiplier, const Pos2D chunkPos) {
    c_u64 adjustedX = static_cast<u64>(static_cast<i64>(chunkPos.x)) * static_cast<u64>(seedMultiplier.x);
    c_u64 adjustedZ = static_cast<u64>(static_cast<i64>(chunkPos.z)) * static_cast<u64>(seedMultiplier.z);
    m_rng.setSeed((adjustedX ^ adjustedZ) ^ static_cast<u64>(m_g->getWorldSeed()));
}


MU void AbstractMapGen::setupRNG(const Generator* g, RNG& rng, const Pos2DTemplate<i64> seedMultiplier, const Pos2D chunkPos) {
    c_u64 adjustedX = static_cast<u64>(static_cast<i64>(chunkPos.x)) * static_cast<u64>(seedMultiplier.x);
    c_u64 adjustedZ = static_cast<u64>(static_cast<i64>(chunkPos.z)) * static_cast<u64>(seedMultiplier.z);
    rng.setSeed((adjustedX ^ adjustedZ) ^ static_cast<u64>(g->getWorldSeed()));
}
