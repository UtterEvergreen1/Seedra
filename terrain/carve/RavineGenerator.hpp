#pragma once

#include <array>

#include "AbstractMapGen.hpp"

/**
 * @class RavineGenerator
 * @brief A final class responsible for generating ravines in the world.
 * Inherits from AbstractMapGen.
 */
class RavineGenerator final : public AbstractMapGen {
public:
    /**
     * @brief Constructs a RavineGenerator object.
     * @param world Reference to the World object.
     */
    explicit RavineGenerator(World &world) : AbstractMapGen(world) {
    }

    /**
     * @brief Default destructor for RavineGenerator.
     */
    ~RavineGenerator() override = default;

    /**
     * @brief Determines the starting chunks for ravine generation within a given range.
     * @param g Pointer to the Generator object.
     * @param lower The lower bound of the chunk range.
     * @param upper The upper bound of the chunk range.
     * @return A vector of 2D positions representing the starting chunks.
     */
    MU static Pos2DVec_t getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper);

    /**
     * @brief Carves a ravine from a starting chunk across all chunks in the grid using a precomputed trajectory.
     */
    void addFeature(const CarveChunkGrid &grid, Pos2D baseChunk, bool accurate);

    /**
     * @brief Adds a ravine feature to the world.
     * @param worldIn Reference to the World object.
     * @param baseChunk The base chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(World &worldIn, Pos2D baseChunk, bool accurate) override;

    /**
     * @brief Adds a ravine feature to a chunk.
     * @param chunkPrimer Pointer to the ChunkPrimer object.
     * @param baseChunk The base chunk position.
     * @param currentChunk The current chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(ChunkPrimer *chunkPrimer, Pos2D baseChunk, Pos2D currentChunk, bool accurate) override;

    /**
     * @brief Adds a tunnel to a chunk as part of the ravine generation.
     */
    void addTunnel(ChunkPrimer *chunkPrimer, i64 randomSeed, Pos2D currentChunk, DoublePos3D tunnel, float angle,
                   float slope, float curvature, int theStartSegment, int theEndSegment, double theWidthMultiplier,
                   bool accurate);

private:
    using RavineShape = std::array<float, 128>;

    struct RecordedSegment {
        DoublePos3D pos;
        double width;
        double height;
        int index;
    };

    static RavineShape makeRavineShape(RNG &rng);

    void carveSegment(ChunkPrimer *chunkPrimer, Pos2D currentChunk, const DoublePos3D &pos,
                      double width, double height, const RavineShape &shape) const;

    /**
     * @brief Checks if a block can be replaced during ravine generation.
     * @param blockAt The block at the current position.
     * @param blockAbove The block above the current position.
     * @return True if the block can be replaced, false otherwise.
     */
    static bool canReplaceBlock(u16 blockAt, u16 blockAbove);
};
