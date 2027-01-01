#pragma once

#include <array>

#include "AbstractMapGen.hpp"

/**
 * @class CaveGenerator
 * @brief Final class for generating cave systems in the world.
 *
 * This class extends AbstractMapGen and provides methods for generating
 * tunnels and rooms within a cave system. It operates on both the world
 * (batched across a chunk range with per-chunk exactness) and individual chunk levels.
 */
class CaveGenerator final : public AbstractMapGen {
public:
    /**
     * @brief Constructs a CaveGenerator object.
     * @param world Reference to the world object used for generation.
     */
    explicit CaveGenerator(World &world) : AbstractMapGen(world) {
    }

    /**
     * @brief Virtual destructor for CaveGenerator.
     */
    ~CaveGenerator() override = default;

    /**
     * @brief Retrieves the starting chunks for cave generation within a given range.
     * @param g Pointer to the generator.
     * @param lower The lower bound of the range.
     * @param upper The upper bound of the range.
     * @return A vector of starting chunk positions.
     */
    MU static Pos2DVec_t getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper);

    /**
     * @brief Carves all caves from a starting chunk across all chunks in the grid using precomputed trajectories.
     * @param grid Flat grid of loaded chunks in the target AreaRange.
     * @param baseChunk The starting chunk position (with m_rng already seeded for baseChunk).
     * @param accurate Whether to apply ocean biome validity checks.
     */
    void addFeature(const CarveChunkGrid &grid, Pos2D baseChunk, bool accurate);

    /**
     * @brief Adds a cave feature to the world at the specified chunk position.
     * @param worldIn Reference to the world object.
     * @param baseChunk The base chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(World &worldIn, Pos2D baseChunk, bool accurate) override;

    /**
     * @brief Adds a cave feature to the specified chunk.
     * @param chunkPrimer Pointer to the chunk primer.
     * @param baseChunk The base chunk position.
     * @param currentChunk The current chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(ChunkPrimer *chunkPrimer, Pos2D baseChunk, Pos2D currentChunk, bool accurate) override;

    /**
     * @brief Adds a tunnel to the specified chunk.
     */
    void addTunnel(ChunkPrimer *chunkPrimer, i64 theSeedModifier, Pos2D currentChunk, DoublePos3D startPos,
                   float theWidth, float theDirection, float theSlope, int theCurrentSegment, int theMaxSegment,
                   double theHeightMultiplier, bool accurate);

    /**
     * @brief Adds a room to the specified chunk.
     */
    void addRoom(ChunkPrimer *chunkPrimer, i64 seedModifier, Pos2D currentChunk, const DoublePos3D &roomStart, RNG &rng,
                 bool accurate);

private:
    struct RecordedSegment {
        DoublePos3D pos;
        double width;
        double height;
        int index;
    };

    struct RecordedBranch {
        DoublePos3D origin;
        float baseWidth = 0.0F;
        int maxSegment = 0;
        int segCount = 0;
        bool isRoom = false;
        mutable i8 originOcean = -1; // -1: unknown, 0: false, 1: true
        ChunkBounds bounds;
        std::array<RecordedSegment, MAX_TUNNEL_SEGMENTS> segs{};
    };

    struct RecordedTunnel {
        RecordedBranch trunk;
        bool hasBranches = false;
        std::array<RecordedBranch, 2> branches{};
        ChunkBounds subtreeBounds;
    };

    void recordBranch(RecordedBranch &out, i64 seedModifier, DoublePos3D startPos, float width, float yaw, float pitch,
                      int startSegment, int maxSegment, double heightScale, bool allowSplit,
                      RecordedBranch *outBranches, bool &outHasBranches) const;

    void replayBranch(ChunkPrimer *chunkPrimer, Pos2D currentChunk, const RecordedBranch &branch,
                      int yScaleOffset, bool checkOcean) const;

    void replayTunnel(const CarveChunkGrid &grid, Pos2D baseChunk, const RecordedTunnel &tunnel,
                      int yScaleOffset, bool checkOcean) const;

    void carveSegment(ChunkPrimer *chunkPrimer, Pos2D currentChunk, const DoublePos3D &pos,
                      double width, double height, int yScaleOffset, bool checkOcean) const;

    ND bool isOriginOcean(const RecordedBranch &branch) const;

    /**
     * @brief Checks if a block can be replaced during cave generation.
     * @param blockAt The block ID at the current position.
     * @param blockAbove The block ID above the current position.
     * @return True if the block can be replaced, false otherwise.
     */
    static bool canReplaceBlock(u16 blockAt, u16 blockAbove);
};
