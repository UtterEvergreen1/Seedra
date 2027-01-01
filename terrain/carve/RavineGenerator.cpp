#include "RavineGenerator.hpp"

#include "common/MathHelper.hpp"
#include "common/constants.hpp"
#include "lce/blocks/__include.hpp"

using namespace lce::blocks;


MU Pos2DVec_t RavineGenerator::getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper) {
    RNG rng;
    const Pos2DTemplate<i64> seedMultiplier = getSeedMultiplier(g);

    lower = lower - CHUNK_RANGE;
    upper = upper + CHUNK_RANGE;

    Pos2DVec_t chunkPositions;
    c_int sizeChecked = std::abs(upper.x - lower.x) * std::abs(upper.z - lower.z);
    const auto reserveSize = static_cast<size_t>(static_cast<float>(sizeChecked) * RESERVE_MULTIPLIER / 50.0F + 4);
    chunkPositions.reserve(reserveSize);

    Pos2D chunkPos;
    for (chunkPos.x = lower.x; chunkPos.x <= upper.x; ++chunkPos.x) {
        for (chunkPos.z = lower.z; chunkPos.z <= upper.z; ++chunkPos.z) {
            RavineGenerator::setupRNG(g, rng, seedMultiplier, chunkPos);

            if EXPECT_FALSE(rng.nextInt(50) == 0) {
                chunkPositions.emplace_back(chunkPos.asType<int>());
            }
        }
    }

    return chunkPositions;
}


RavineGenerator::RavineShape RavineGenerator::makeRavineShape(RNG &rng) {
    RavineShape shape{};
    float scale = 1.0F;
    for (size_t y = 0; y < shape.size(); ++y) {
        if (y == 0 || rng.nextInt(3) == 0) {
            c_float a = rng.nextFloat();
            c_float b = rng.nextFloat();
            scale = b * a + 1.0F;
        }
        shape[y] = scale * scale;
    }
    return shape;
}


bool RavineGenerator::canReplaceBlock(c_u16 blockAt, c_u16 blockAbove) {
    switch (blockAt) {
        case STONE_ID:
        case GRASS_ID:
        case DIRT_ID:
        case SANDSTONE_ID:
        case SNOW_ID:
        case MYCELIUM_ID:
        case STAINED_HARDENED_CLAY_ID:
        case HARDENED_CLAY_ID:
        case RED_SANDSTONE_ID:
            return true;
        case SAND_ID:
        case GRAVEL_ID:
            return !isWaterBlock(blockAbove);
        default:
            return false;
    }
}


void RavineGenerator::carveSegment(ChunkPrimer *chunkPrimer, const Pos2D currentChunk, const DoublePos3D &pos,
                                   c_double width, c_double height, const RavineShape &shape) const {
    const CarveBox box = getChunkBox(currentChunk, pos, width, height);
    c_int chunkX = currentChunk.x * 16;
    c_int chunkZ = currentChunk.z * 16;

    for (int x = box.x0; x < box.x1; ++x) {
        c_double dx = (static_cast<double>(x + chunkX) + 0.5 - pos.x) / width;
        for (int z = box.z0; z < box.z1; ++z) {
            c_double dz = (static_cast<double>(z + chunkZ) + 0.5 - pos.z) / width;
            c_double distance = dx * dx + dz * dz;
            if (distance >= 1.0) continue;

            bool isTopBlock = false;
            for (int y = box.y1 - 1; y >= box.y0; --y) {
                c_double dy = (static_cast<double>(y) + 0.5 - pos.y) / height;
                if (distance * static_cast<double>(shape[static_cast<size_t>(y)]) + dy * dy / 6.0 >= 1.0) continue;

                c_u16 block = chunkPrimer->getBlockId(x, y, z);
                if (block == GRASS_ID || block == MYCELIUM_ID) isTopBlock = true;
                if (!canReplaceBlock(block, chunkPrimer->getBlockId(x, y + 1, z))) continue;

                if (y < LAVA_LEVEL) {
                    chunkPrimer->setBlockId(x, y, z, STILL_LAVA_ID);
                } else {
                    chunkPrimer->setBlockId(x, y, z, AIR_ID);
                    if (isTopBlock && chunkPrimer->getBlockId(x, y - 1, z) == DIRT_ID) {
                        chunkPrimer->setBlockId(x, y - 1, z, getBiomeTopBlock(chunkX + x, chunkZ + z));
                    }
                }
            }
        }
    }
}


// ---------------------------------------------------------------------------------------------------------------------
//  Per-chunk carving (ChunkPrimer*)
// ---------------------------------------------------------------------------------------------------------------------


void RavineGenerator::addFeature(ChunkPrimer *chunkPrimer, const Pos2D baseChunk, const Pos2D currentChunk,
                                 c_bool accurate) {
    if EXPECT_FALSE(m_rng.nextInt(50) == 0) {
        DoublePos3D tunnelStart;
        tunnelStart.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));
        c_int maxY = m_rng.nextInt(40) + 8;
        tunnelStart.y = static_cast<double>(m_rng.nextInt(maxY) + 20);
        tunnelStart.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));

        c_float yaw = m_rng.nextFloat() * (PI_FLOAT * 2.0F);
        c_float pitch = (m_rng.nextFloat() - 0.5F) * 2.0F / 8.0F;
        float width = m_rng.nextFloat() * 2.0F;
        width = (width + m_rng.nextFloat()) * 2.0F;
        c_i64 seed = m_rng.nextLongI();

        addTunnel(chunkPrimer, seed, currentChunk, tunnelStart, width, yaw, pitch, 0, 0, 3.0, accurate);
    }
}


void RavineGenerator::addTunnel(ChunkPrimer *chunkPrimer, c_i64 randomSeed, const Pos2D currentChunk,
                                DoublePos3D tunnel, c_float angle, float slope, float curvature,
                                int theStartSegment, int theEndSegment, c_double theWidthMultiplier,
                                c_bool accurate) {
    const DoublePos3D origin = tunnel;
    c_double centerX = currentChunk.x * 16 + 8;
    c_double centerZ = currentChunk.z * 16 + 8;

    RNG rng;
    rng.setSeed(static_cast<u64>(randomSeed));

    if (theEndSegment < 1) {
        constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
        theEndSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    }

    bool isSegmentAtCenter = false;
    if (theStartSegment == -1) {
        theStartSegment = theEndSegment / 2;
        isSegmentAtCenter = true;
    }

    const RavineShape shape = makeRavineShape(rng);
    c_bool checkOcean = accurate && hasAquaticCaves(m_g->getLCEVersion());

    float curvatureChangeRate = 0.0F;
    float slopeChangeRate = 0.0F;

    for (int i = theStartSegment; i < theEndSegment; ++i) {
        double adjustedWidth = 1.5 + static_cast<double>(
            MathHelper::sin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(theEndSegment)) * angle);
        double adjustedHeight = adjustedWidth * theWidthMultiplier;

        adjustedWidth *= static_cast<double>(rng.nextFloat()) * 0.25 + 0.75;
        adjustedHeight *= static_cast<double>(rng.nextFloat()) * 0.25 + 0.75;

        c_float cosCurvature = MathHelper::cos(curvature);
        tunnel.x += static_cast<double>(MathHelper::cos(slope) * cosCurvature);
        tunnel.y += static_cast<double>(MathHelper::sin(curvature));
        tunnel.z += static_cast<double>(MathHelper::sin(slope) * cosCurvature);

        c_float p1 = rng.nextFloat();
        c_float p2 = rng.nextFloat();
        c_float p3 = rng.nextFloat();
        c_float y1 = rng.nextFloat();
        c_float y2 = rng.nextFloat();
        c_float y3 = rng.nextFloat();

        curvature = curvature * 0.7F + slopeChangeRate * 0.05F;
        slopeChangeRate = slopeChangeRate * 0.8F + (p1 - p2) * p3 * 2.0F;

        slope += curvatureChangeRate * 0.05F;
        curvatureChangeRate = curvatureChangeRate * 0.5F + (y1 - y2) * y3 * 4.0F;

        if (!isSegmentAtCenter && rng.nextInt(4) == 0) continue;

        c_double dx = tunnel.x - centerX;
        c_double dz = tunnel.z - centerZ;
        c_double left = static_cast<double>(theEndSegment - i);
        c_double limit = static_cast<double>(angle + 18.0F);
        if (dx * dx + dz * dz - left * left > limit * limit) return;

        if (!isNearChunk(currentChunk, tunnel.x, tunnel.z, adjustedWidth)) continue;
        if (isTouchingWater(chunkPrimer, getChunkBox(currentChunk, tunnel, adjustedWidth, adjustedHeight))) continue;
        if (checkOcean && isOceanAt(origin.x, origin.z)) return;

        carveSegment(chunkPrimer, currentChunk, tunnel, adjustedWidth, adjustedHeight, shape);
        if (isSegmentAtCenter) return;
    }
}


// ---------------------------------------------------------------------------------------------------------------------
//  Batched multi-chunk carving (precomputed trajectory + per-chunk exact replay)
// ---------------------------------------------------------------------------------------------------------------------


void RavineGenerator::addFeature(const CarveChunkGrid &grid, const Pos2D baseChunk, c_bool accurate) {
    if (grid.isEmpty()) return;
    if EXPECT_TRUE(m_rng.nextInt(50) != 0) return;

    DoublePos3D tunnel;
    tunnel.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));
    c_int maxY = m_rng.nextInt(40) + 8;
    tunnel.y = static_cast<double>(m_rng.nextInt(maxY) + 20);
    tunnel.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));

    float slope = m_rng.nextFloat() * (PI_FLOAT * 2.0F);
    float curvature = (m_rng.nextFloat() - 0.5F) * 2.0F / 8.0F;
    float angle = m_rng.nextFloat() * 2.0F;
    angle = (angle + m_rng.nextFloat()) * 2.0F;
    c_i64 randomSeed = m_rng.nextLongI();

    // Ravines do not branch, so an ocean-started ravine never carves any chunk.
    if (accurate && hasAquaticCaves(m_g->getLCEVersion()) && isOceanAt(tunnel.x, tunnel.z)) {
        return;
    }

    RNG rng;
    rng.setSeed(static_cast<u64>(randomSeed));
    constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
    c_int maxSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    const RavineShape shape = makeRavineShape(rng);

    std::array<RecordedSegment, MAX_TUNNEL_SEGMENTS> segs{};
    int segCount = 0;
    ChunkBounds bounds;

    float curvatureChangeRate = 0.0F;
    float slopeChangeRate = 0.0F;

    for (int i = 0; i < maxSegment; ++i) {
        double adjustedWidth = 1.5 + static_cast<double>(
            MathHelper::sin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(maxSegment)) * angle);
        double adjustedHeight = adjustedWidth * 3.0;

        adjustedWidth *= static_cast<double>(rng.nextFloat()) * 0.25 + 0.75;
        adjustedHeight *= static_cast<double>(rng.nextFloat()) * 0.25 + 0.75;

        c_float cosCurvature = MathHelper::cos(curvature);
        tunnel.x += static_cast<double>(MathHelper::cos(slope) * cosCurvature);
        tunnel.y += static_cast<double>(MathHelper::sin(curvature));
        tunnel.z += static_cast<double>(MathHelper::sin(slope) * cosCurvature);

        c_float p1 = rng.nextFloat();
        c_float p2 = rng.nextFloat();
        c_float p3 = rng.nextFloat();
        c_float y1 = rng.nextFloat();
        c_float y2 = rng.nextFloat();
        c_float y3 = rng.nextFloat();

        curvature = curvature * 0.7F + slopeChangeRate * 0.05F;
        slopeChangeRate = slopeChangeRate * 0.8F + (p1 - p2) * p3 * 2.0F;

        slope += curvatureChangeRate * 0.05F;
        curvatureChangeRate = curvatureChangeRate * 0.5F + (y1 - y2) * y3 * 4.0F;

        if (rng.nextInt(4) == 0) continue;

        segs[static_cast<size_t>(segCount++)] = {tunnel, adjustedWidth, adjustedHeight, i};
        bounds.includeNear(tunnel.x, tunnel.z, adjustedWidth);
    }

    if (bounds.isEmpty()) return;

    c_int minCx = std::max({grid.lower.x, baseChunk.x - CHUNK_RANGE, bounds.minX});
    c_int maxCx = std::min({grid.upper.x, baseChunk.x + CHUNK_RANGE, bounds.maxX});
    c_int minCz = std::max({grid.lower.z, baseChunk.z - CHUNK_RANGE, bounds.minZ});
    c_int maxCz = std::min({grid.upper.z, baseChunk.z + CHUNK_RANGE, bounds.maxZ});
    if (minCx > maxCx || minCz > maxCz) return;

    c_double limit = static_cast<double>(angle + 18.0F);
    c_double limitSq = limit * limit;

    for (int cx = minCx; cx <= maxCx; ++cx) {
        c_double centerX = cx * 16 + 8;
        for (int cz = minCz; cz <= maxCz; ++cz) {
            ChunkPrimer *chunkPrimer = grid.get(cx, cz);
            if (chunkPrimer == nullptr) continue;

            const Pos2D currentChunk(cx, cz);
            c_double centerZ = cz * 16 + 8;

            for (int idx = 0; idx < segCount; ++idx) {
                const RecordedSegment &seg = segs[static_cast<size_t>(idx)];
                c_double dx = seg.pos.x - centerX;
                c_double dz = seg.pos.z - centerZ;
                c_double left = static_cast<double>(maxSegment - seg.index);
                if (dx * dx + dz * dz - left * left > limitSq) break;

                if (!isNearChunk(currentChunk, seg.pos.x, seg.pos.z, seg.width)) continue;
                if (isTouchingWater(chunkPrimer, getChunkBox(currentChunk, seg.pos, seg.width, seg.height))) continue;

                carveSegment(chunkPrimer, currentChunk, seg.pos, seg.width, seg.height, shape);
            }
        }
    }
}


void RavineGenerator::addFeature(World &worldIn, const Pos2D baseChunk, c_bool accurate) {
    Pos2D lower(m_genBounds.m_minX >> 4, m_genBounds.m_minZ >> 4);
    Pos2D upper(m_genBounds.m_maxX >> 4, m_genBounds.m_maxZ >> 4);
    lower.x = std::max(lower.x, baseChunk.x - CHUNK_RANGE);
    lower.z = std::max(lower.z, baseChunk.z - CHUNK_RANGE);
    upper.x = std::min(upper.x, baseChunk.x + CHUNK_RANGE);
    upper.z = std::min(upper.z, baseChunk.z + CHUNK_RANGE);
    if (lower.x > upper.x || lower.z > upper.z) return;

    const CarveChunkGrid grid(worldIn, lower, upper);
    addFeature(grid, baseChunk, accurate);
}
