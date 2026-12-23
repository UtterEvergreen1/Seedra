#pragma once

#include <array>
#include <functional>
#include <map>

#include "common/Pos2DTemplate.hpp"
#include "common/Pos3DTemplate.hpp"
#include "common/rng.hpp"
#include "terrain/ChunkPrimer.hpp"

class Generator;

/**
 * @class PillageCarver
 * @brief Underwater caves, underwater ravines, caves and ravines of LCEVERSION::PILLAGE (PS4 1.95).
 *
 * This version carves one chunk at a time. Every tunnel is followed from its start again for each chunk it can reach,
 * and the checks for water and oceans only see that chunk, so the result can not be carved for many chunks at once.
 */
class PillageCarver {
public:
    explicit PillageCarver(const Generator& g) : m_g(&g) {}

    /// Runs all four carvers on the chunk, in the order of the game.
    void carve(ChunkPrimer* chunk, Pos2D chunkPos);

private:
    static constexpr int CHUNK_RANGE = 8;
    using RavineShape = std::array<float, 128>;

    /// State of one tunnel, ravine or branch
    struct Tunnel {
        i64 seed;
        DoublePos3D pos;
        float width;
        float yaw;
        float pitch;
        int segment;    ///< first segment, -1 for a room
        int maxSegment; ///< 0: choose the length
        double heightScale;
    };

    /// The blocks of the chunk a segment can touch (max is not included)
    struct Box {
        int x0, x1, y0, y1, z0, z1;
        ND bool isEmpty() const { return x0 >= x1 || y0 >= y1 || z0 >= z1; }
    };

    const Generator* m_g;
    ChunkPrimer* m_chunk = nullptr;
    Pos2D m_chunkPos;
    std::map<std::pair<int, int>, bool> m_oceans; ///< oceans already looked up

    ND bool isOceanAt(double x, double z);
    ND bool isNear(double x, double z, double width) const;
    ND Box getBox(const DoublePos3D& pos, double width, double height) const;
    static RavineShape makeRavineShape(RNG& rng);
    void forEachStart(bool underwater, const std::function<void(RNG&, Pos2D)>& feature);

    // caves and ravines
    void addCaves(RNG& rng, Pos2D start);
    void addRavine(RNG& rng, Pos2D start);
    void carveCave(Tunnel t);
    void carveRavine(Tunnel t);
    ND bool isTouchingWater(const Box& box) const;
    void carveSegment(const DoublePos3D& pos, double width, double height, const RavineShape* shape);
    void removeBlock(int x, int y, int z, bool isTopBlock);
    static bool canReplaceBlock(u16 block, u16 blockAbove);

    // underwater caves and ravines
    void addUnderwaterCaves(RNG& rng, Pos2D start);
    void addUnderwaterRavine(RNG& rng, Pos2D start);
    void carveUnderwaterCave(Tunnel t);
    void carveUnderwaterRavine(Tunnel t);
    bool carveUnderwaterSegment(RNG& rng, const DoublePos3D& pos, float width, float height, const RavineShape* shape,
                                const DoublePos3D& start);
    void floodBlock(int x, int y, int z);
    static bool canReplaceUnderwater(u16 block);
};
