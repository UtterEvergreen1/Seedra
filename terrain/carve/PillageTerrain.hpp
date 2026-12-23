#pragma once

#include <array>
#include <vector>

#include "common/Pos2DTemplate.hpp"
#include "common/rng.hpp"
#include "terrain/ChunkPrimer.hpp"
#include "terrain/noise/NoiseGen.hpp"

class Generator;

/**
 * @class PillageTerrain
 * @brief Land and surface of LCEVERSION::PILLAGE (PS4 1.95), including icebergs and badlands.
 *
 * Some noises of this version are not made from the seed of the world, but from the seed that was open before it:
 * the shape of icebergs and the pillars of eroded badlands. After starting the game that seed is 0.
 */
class PillageTerrain {
public:
    /**
     * @param g The generator with the seed of the world.
     * @param previousSeed The seed that was open before this world, 0 if the game was just started.
     */
    explicit PillageTerrain(const Generator& g, i64 previousSeed = 0);

    /// Fills an empty chunk with land, water and the blocks of the surface.
    void provideChunk(ChunkPrimer* chunk, Pos2D chunkPos);

private:
    static constexpr int SEA_LEVEL = 63;
    static constexpr int TOP_Y = 127;           ///< nothing is above
    static constexpr int CELLS_Y = 17;          ///< heights in the density grid, 8 blocks apart
    static constexpr int BORDER = 32;           ///< blocks to the edge of the world where the land gets lower

    using Block = lce::BlockState;
    using Density = std::array<double, 5 * CELLS_Y * 5>;

    /// Colors of the badlands, repeating every 64 blocks
    struct ClayBands {
        std::vector<Block> blocks;
        NoiseGeneratorPerlin<1> offset;
    };

    /// What a biome puts on the land
    struct Surface {
        Block top, filler, seaFloor;
        int seaFloorDepth;  ///< blocks below the sea level where the sea floor starts
        float temperature;
    };

    const Generator* m_g;
    ChunkPrimer* m_chunk = nullptr;
    Pos2D m_chunkPos;
    RNG m_rng;
    Density m_density{};
    ClayBands m_bands;
    NoiseGeneratorPerlin<4> m_icebergNoise, m_pillarNoise;
    NoiseGeneratorPerlin<1> m_icebergRoofNoise, m_pillarRoofNoise;

    void setBands();
    void calculateDensity();
    void placeLand();
    ND double getBorderFalloff(int blockX, int blockZ) const;

    void placeSurface();
    ND Surface getSurface(biome_t biome, int blockX, int blockZ, double noise) const;
    void buildColumn(int x, int z, const Surface& surface, double noise);
    void buildSwampWater(int x, int z, int blockX, int blockZ);
    void buildIceberg(int blockX, int blockZ, double noise);
    void buildBadlands(biome_t biome, int blockX, int blockZ, double noise);
    ND static float getFrozenOceanTemperature(int blockX, int blockZ);
};
