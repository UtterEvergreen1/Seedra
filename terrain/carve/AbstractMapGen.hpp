#pragma once

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <unordered_map>
#include <vector>

#include "lce/blocks/__include.hpp"
#include "terrain/ChunkPrimer.hpp"
#include "terrain/World.hpp"

/**
 * @struct CarveBiomeSlab
 * @brief Precomputed 2D slab of scale-1 biome IDs stored in X-major u8 layout (matching carver scan order)
 *        for compact L2/L3-friendly O(1) biome lookups during batched carving.
 */
struct CarveBiomeSlab {
    int minX = 0, minZ = 0;
    int sizeX = 0, sizeZ = 0;
    u8 *data = nullptr;

    CarveBiomeSlab() = default;
    CarveBiomeSlab(const Generator *g, int minBlockX, int minBlockZ, int width, int height);
    ~CarveBiomeSlab() {
        if (data != nullptr) std::free(data);
    }
    CarveBiomeSlab(const CarveBiomeSlab &) = delete;
    CarveBiomeSlab &operator=(const CarveBiomeSlab &) = delete;

    ND bool tryGet(c_int bx, c_int bz, biome_t &out) const noexcept {
        if (data == nullptr) return false;
        c_int dx = bx - minX;
        c_int dz = bz - minZ;
        if (static_cast<u32>(dx) < static_cast<u32>(sizeX) &&
            static_cast<u32>(dz) < static_cast<u32>(sizeZ)) {
            out = static_cast<biome_t>(data[static_cast<size_t>(dx) * static_cast<size_t>(sizeZ) + static_cast<size_t>(dz)]);
            return true;
        }
        return false;
    }
};

/**
 * @struct CarveChunkGrid
 * @brief Flat O(1) lookup grid of loaded ChunkPrimers over a chunk AreaRange for fast batched carving.
 */
struct CarveChunkGrid {
    Pos2D lower{};
    Pos2D upper{};
    int spanZ = 0;
    std::vector<ChunkPrimer*> chunks;

    CarveChunkGrid() = default;

    CarveChunkGrid(World& world, const Pos2D lowerIn, const Pos2D upperIn)
        : lower(lowerIn), upper(upperIn), spanZ(upperIn.z - lowerIn.z + 1) {
        c_int spanX = upperIn.x - lowerIn.x + 1;
        if (spanX <= 0 || spanZ <= 0) {
            spanZ = 0;
            return;
        }
        chunks.resize(static_cast<size_t>(spanX) * static_cast<size_t>(spanZ), nullptr);
        for (int cx = lower.x; cx <= upper.x; ++cx) {
            for (int cz = lower.z; cz <= upper.z; ++cz) {
                chunks[static_cast<size_t>(cx - lower.x) * static_cast<size_t>(spanZ) +
                       static_cast<size_t>(cz - lower.z)] = world.getChunk({cx, cz});
            }
        }
    }

    ND ChunkPrimer* get(c_int cx, c_int cz) const {
        return chunks[static_cast<size_t>(cx - lower.x) * static_cast<size_t>(spanZ) +
                      static_cast<size_t>(cz - lower.z)];
    }

    ND bool isEmpty() const { return chunks.empty(); }
};

/**
 * @class AbstractMapGen
 * @brief Base class for map generation, providing utilities for generating features like caves and ravines.
 */
class AbstractMapGen {
protected:
    /**
     * @brief The range of chunks to process during generation.
     */
    static constexpr int CHUNK_RANGE = 8;

    /**
     * @brief Multiplier used to reserve memory for generation.
     */
    static constexpr float RESERVE_MULTIPLIER = 1.4F;

    static constexpr int MAX_CARVE_HEIGHT = 120;
    static constexpr int LAVA_LEVEL = 11;
    static constexpr int UNDERWATER_LAVA_LEVEL = 9;
    static constexpr int SEA_LEVEL_TOP = 62;
    static constexpr int MAX_TUNNEL_SEGMENTS = CHUNK_RANGE * 16 - 16; // 112

    struct CarveBox {
        int x0, x1, y0, y1, z0, z1;
    };

    struct ChunkBounds {
        int minX = INT_MAX, maxX = INT_MIN;
        int minZ = INT_MAX, maxZ = INT_MIN;

        void includeNear(c_double x, c_double z, c_double width) {
            c_int cx0 = floorInt((x - 24.0 - width * 2.0) / 16.0);
            c_int cx1 = floorInt((x + 8.0 + width * 2.0) / 16.0) + 1;
            c_int cz0 = floorInt((z - 24.0 - width * 2.0) / 16.0);
            c_int cz1 = floorInt((z + 8.0 + width * 2.0) / 16.0) + 1;
            if (cx0 < minX) minX = cx0;
            if (cx1 > maxX) maxX = cx1;
            if (cz0 < minZ) minZ = cz0;
            if (cz1 > maxZ) maxZ = cz1;
        }

        void merge(const ChunkBounds& other) {
            if (other.minX < minX) minX = other.minX;
            if (other.maxX > maxX) maxX = other.maxX;
            if (other.minZ < minZ) minZ = other.minZ;
            if (other.maxZ > maxZ) maxZ = other.maxZ;
        }

        ND bool isEmpty() const { return minX > maxX || minZ > maxZ; }

        ND bool contains(c_int cx, c_int cz) const {
            return cx >= minX && cx <= maxX && cz >= minZ && cz <= maxZ;
        }
    };

    static constexpr bool hasAquaticCaves(const LCEVERSION version) {
        return version == LCEVERSION::AQUATIC || version == LCEVERSION::PILLAGE;
    }

    static int floorInt(c_double value) { return static_cast<int>(std::floor(value)); }

    static float realSin(c_float value) { return static_cast<float>(std::sin(static_cast<double>(value))); }
    static float realCos(c_float value) { return static_cast<float>(std::cos(static_cast<double>(value))); }

    static bool isWaterBlock(c_u16 block) {
        return block == lce::blocks::FLOWING_WATER_ID || block == lce::blocks::STILL_WATER_ID;
    }

    static bool isNearChunk(const Pos2D chunkPos, c_double x, c_double z, c_double width) {
        c_double centerX = chunkPos.x * 16 + 8;
        c_double centerZ = chunkPos.z * 16 + 8;
        return x >= centerX - 16.0 - width * 2.0 && x <= centerX + 16.0 + width * 2.0 &&
               z >= centerZ - 16.0 - width * 2.0 && z <= centerZ + 16.0 + width * 2.0;
    }

    static CarveBox getChunkBox(const Pos2D chunkPos, const DoublePos3D& pos, c_double width, c_double height) {
        c_int chunkX = chunkPos.x * 16;
        c_int chunkZ = chunkPos.z * 16;
        return {
            std::max(0, floorInt(pos.x - width) - chunkX - 1),
            std::min(16, floorInt(pos.x + width) - chunkX + 1),
            std::max(1, floorInt(pos.y - height) - 1),
            std::min(MAX_CARVE_HEIGHT, floorInt(pos.y + height) + 1),
            std::max(0, floorInt(pos.z - width) - chunkZ - 1),
            std::min(16, floorInt(pos.z + width) - chunkZ + 1)
        };
    }

    static bool isTouchingWater(const ChunkPrimer* chunk, const CarveBox& box) {
        for (int x = box.x0; x < box.x1; ++x) {
            for (int z = box.z0; z < box.z1; ++z) {
                c_bool isEdge = x == box.x0 || x == box.x1 - 1 || z == box.z0 || z == box.z1 - 1;
                for (int y = box.y1 + 1; y >= box.y0 - 1; --y) {
                    if (isWaterBlock(chunk->getBlockId(x, y, z))) return true;
                    if (!isEdge && y > box.y0) y = box.y0;
                }
            }
        }
        return false;
    }

    ND bool isOceanAt(double x, double z) const;

    ND u16 getBiomeTopBlock(int worldX, int worldZ) const;

    const CarveBiomeSlab *m_biomeSlab = nullptr;
    mutable std::unordered_map<u64, bool> m_oceanCache;

public:
    /**
     * @brief Reference to the world object used for generation.
     */
    World &m_world;

    /**
     * @brief Pointer to the generator associated with the world.
     */
    const Generator* m_g;

    /**
     * @brief Random number generator used for feature generation.
     */
    RNG m_rng;

    /**
     * @brief Bounding box defining the generation area.
     */
    BoundingBox m_genBounds = BoundingBox::EMPTY;

    /**
     * @brief Constructs an AbstractMapGen object.
     * @param world Reference to the world object.
     */
    explicit AbstractMapGen(World &world) : m_world(world), m_g(world.getGenerator()) {
    }

    /**
     * @brief Virtual destructor for AbstractMapGen.
     */
    virtual ~AbstractMapGen();

    /**
     * @brief Retrieves the seed multiplier used for caves and ravines.
     * @param g Pointer to the generator.
     * @return The seed multiplier as a 2D position template.
     */
    MU static Pos2DTemplate<i64> getSeedMultiplier(const Generator *g);

    /**
     * @brief Sets up the RNG for caves and ravines.
     * @param seedMultiplier The seed multiplier.
     * @param chunkPos The position of the chunk.
     */
    MU void setupRNG(Pos2DTemplate<i64> seedMultiplier, Pos2D chunkPos);

    /**
     * @brief Sets up the RNG for caves and ravines.
     * @param g Pointer to the generator.
     * @param rng Reference to the RNG.
     * @param seedMultiplier The seed multiplier.
     * @param chunkPos The position of the chunk.
     */
    MU static void setupRNG(const Generator *g, RNG &rng, Pos2DTemplate<i64> seedMultiplier, Pos2D chunkPos);

    /**
     * @brief Sets the generation bounds.
     * @param bounds The bounding box to set.
     */
    void setGenBounds(const BoundingBox &bounds) {
        m_genBounds = bounds;
    }

    /**
     * @brief Swaps the cached ocean biome lookup table with another carver to avoid redundant biome queries.
     */
    void swapOceanCache(AbstractMapGen &other) noexcept {
        m_oceanCache.swap(other.m_oceanCache);
    }

    /**
     * @brief Attaches a precomputed scale-1 biome slab for O(1) biome lookups.
     */
    void setBiomeSlab(const CarveBiomeSlab *slab) noexcept {
        m_biomeSlab = slab;
    }

    /**
     * @brief Generates features within the specified target chunk.
     * @param primer Pointer to the chunk primer.
     * @param target The target chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void generate(ChunkPrimer *primer, Pos2D target, bool accurate = true) {
        Pos2DTemplate<i64> seedMultiplier = getSeedMultiplier(m_world.getGenerator());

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

    /**
     * @brief Adds a feature to the world at the specified chunk position.
     * @param worldIn Reference to the world object.
     * @param baseChunk The base chunk position.
     * @param accurate Whether to use accurate generation.
     */
    virtual void addFeature(World &worldIn, Pos2D baseChunk, bool accurate) = 0;

    /**
     * @brief Adds a feature to the specified chunk.
     * @param chunkPrimer Pointer to the chunk primer.
     * @param baseChunk The base chunk position.
     * @param currentChunk The current chunk position.
     * @param accurate Whether to use accurate generation.
     */
    virtual void addFeature(ChunkPrimer *chunkPrimer, Pos2D baseChunk, Pos2D currentChunk, bool accurate) = 0;
};
