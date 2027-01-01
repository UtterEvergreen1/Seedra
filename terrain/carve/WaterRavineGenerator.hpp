#pragma once

#include <array>

#include "AbstractWaterCaveGen.hpp"

/**
 * @class WaterRavineGenerator
 * @brief A final class responsible for generating water ravines in the world.
 * Inherits from AbstractWaterCaveGen.
 */
class WaterRavineGenerator final : public AbstractWaterCaveGen {
public:
    /**
     * @brief Constructs a WaterRavineGenerator object.
     * @param world Reference to the World object.
     */
    explicit WaterRavineGenerator(World &world) : AbstractWaterCaveGen(world) {
    }

    /**
     * @brief Determines the starting chunks for water ravine generation within a given range.
     * @param g Pointer to the Generator object.
     * @param lower The lower bound of the chunk range.
     * @param upper The upper bound of the chunk range.
     * @return A vector of 2D positions representing the starting chunks.
     */
    MU static Pos2DVec_t getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper);

    /**
     * @brief Carves an underwater ravine from a starting chunk across all chunks in the grid using a precomputed trajectory.
     */
    void addFeature(const CarveChunkGrid &grid, Pos2D baseChunk, bool accurate);

    /**
     * @brief Adds a water ravine feature to the world.
     * @param worldIn Reference to the World object.
     * @param baseChunk The base chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(World &worldIn, Pos2D baseChunk, bool accurate) override;

    /**
     * @brief Adds a water ravine feature to a chunk.
     * @param chunkPrimer Pointer to the ChunkPrimer object.
     * @param baseChunk The base chunk position.
     * @param currentChunk The current chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(ChunkPrimer *chunkPrimer, Pos2D baseChunk, Pos2D currentChunk, bool accurate) override;

    /**
     * @brief Adds a tunnel to a chunk as part of the water ravine generation.
     */
    void addTunnel(ChunkPrimer *chunkPrimer, i64 randomSeed, Pos2D currentChunk,
                   DoublePos3D tunnel, float angle, float slope, float curvature,
                   int tunnelStartSegment, int tunnelEndSegment, double widthMultiplier);

private:
    using RavineShape = std::array<float, 128>;

    struct RecordedSegment {
        DoublePos3D pos;
        float width;
        float height;
        float yawAfter;
        float pitchAfter;
        float yawChangeAfter;
        float pitchChangeAfter;
        u64 rngSeedAfterStep;
        int index;
    };

    static RavineShape makeRavineShape(RNG &rng);

    bool carveUnderwaterSegment(ChunkPrimer *chunkPrimer, Pos2D currentChunk, RNG &rng, const DoublePos3D &pos,
                                float width, float height, const RavineShape &shape, const DoublePos3D &origin,
                                i8 &originOceanCache) const;

    void carveRavineLive(ChunkPrimer *chunkPrimer, Pos2D currentChunk, RNG &rng, const DoublePos3D &origin,
                         DoublePos3D pos, float baseWidth, float yaw, float pitch, float yawChange, float pitchChange,
                         int startSegment, int maxSegment, const RavineShape &shape, bool isSegmentAtCenter,
                         i8 &originOceanCache) const;
};
