#pragma once

#include <array>

#include "AbstractWaterCaveGen.hpp"

/**
 * @class WaterCaveGenerator
 * @brief A final class responsible for generating water caves in the world.
 * Inherits from AbstractWaterCaveGen.
 */
class WaterCaveGenerator final : public AbstractWaterCaveGen {
public:
    /**
     * @brief Constructs a WaterCaveGenerator object.
     * @param world Reference to the World object.
     */
    explicit WaterCaveGenerator(World &world) : AbstractWaterCaveGen(world) {
    }

    /**
     * @brief Determines the starting chunks for water cave generation within a given range.
     * @param g Pointer to the Generator object.
     * @param lower The lower bound of the chunk range.
     * @param upper The upper bound of the chunk range.
     * @return A vector of 2D positions representing the starting chunks.
     */
    MU static Pos2DVec_t getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper);

    /**
     * @brief Carves all underwater caves from a starting chunk across all chunks in the grid using precomputed trajectories.
     */
    void addFeature(const CarveChunkGrid &grid, Pos2D baseChunk, bool accurate);

    /**
     * @brief Adds a water cave feature to the world.
     * @param worldIn Reference to the World object.
     * @param baseChunk The base chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(World &worldIn, Pos2D baseChunk, bool accurate) override;

    /**
     * @brief Checks if a block can be replaced during water cave generation.
     * @param blockAt The block at the current position.
     * @return True if the block can be replaced, false otherwise.
     */
    static bool canReplaceBlock(u16 blockAt) { return canReplaceUnderwaterBlock(blockAt); }

    /**
     * @brief Adds a water cave feature to a chunk.
     * @param chunkPrimer Pointer to the ChunkPrimer object.
     * @param baseChunk The base chunk position.
     * @param currentChunk The current chunk position.
     * @param accurate Whether to use accurate generation.
     */
    void addFeature(ChunkPrimer *chunkPrimer, Pos2D baseChunk, Pos2D currentChunk, bool accurate) override;

    /**
     * @brief Adds a room to a chunk as part of the water cave generation.
     */
    void addRoom(i64 seedModifier, Pos2D target, ChunkPrimer *chunkPrimer, const DoublePos3D &roomStart, RNG &rng);

    /**
     * @brief Adds a tunnel to a chunk as part of the water cave generation.
     */
    void addTunnel(ChunkPrimer *chunkPrimer, c_i64 seedModifier, Pos2D chunk, DoublePos3D start, c_float theTunnelWidth,
                   float tunnelDirection, float theTunnelSlope, int currentTunnelSegment, int maxTunnelSegment,
                   c_double theHeightMultiplier);

private:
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

    struct RecordedBranch {
        DoublePos3D origin;
        float baseWidth = 0.0F;
        double heightScale = 1.0;
        float pitchScale = 0.7F;
        int maxSegment = 0;
        int splitPoint = 0;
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

    bool carveUnderwaterSegment(ChunkPrimer *chunkPrimer, Pos2D currentChunk, RNG &rng, const DoublePos3D &pos,
                                float width, float height, const DoublePos3D &origin, i8 &originOceanCache) const;

    void carveTunnelLive(ChunkPrimer *chunkPrimer, Pos2D currentChunk, RNG &rng, const DoublePos3D &origin,
                         DoublePos3D pos, float baseWidth, float yaw, float pitch, float yawChange, float pitchChange,
                         int startSegment, int maxSegment, double heightScale, int splitPoint, float pitchScale,
                         bool isRoom, i8 &originOceanCache) const;

    void recordBranch(RecordedBranch &out, i64 seedModifier, DoublePos3D startPos, float width, float yaw, float pitch,
                      int startSegment, int maxSegment, double heightScale, bool allowSplit,
                      RecordedBranch *outBranches, bool &outHasBranches) const;

    void replayBranch(ChunkPrimer *chunkPrimer, Pos2D currentChunk, const RecordedBranch &branch) const;

    void replayTunnel(const CarveChunkGrid &grid, Pos2D baseChunk, const RecordedTunnel &tunnel) const;
};
