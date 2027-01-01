#include "WaterRavineGenerator.hpp"

#include <algorithm>

#include "common/constants.hpp"
#include "lce/blocks/__include.hpp"

using namespace lce::blocks;


MU Pos2DVec_t WaterRavineGenerator::getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper) {
    Pos2DVec_t chunkPositions;
    c_int sizeChecked = std::abs(upper.x - lower.x) * std::abs(upper.z - lower.z);
    const auto reserveSize = static_cast<size_t>(static_cast<float>(sizeChecked) * RESERVE_MULTIPLIER / 20.0F + 4);
    chunkPositions.reserve(reserveSize);

    lower = lower - CHUNK_RANGE;
    upper = upper + CHUNK_RANGE;

    RNG rng;
    const Pos2D seedMultiplier = getSeedMultiplier(g);

    Pos2D chunkPos;
    for (chunkPos.x = lower.x; chunkPos.x <= upper.x; ++chunkPos.x) {
        for (chunkPos.z = lower.z; chunkPos.z <= upper.z; ++chunkPos.z) {
            setupRNG(g, rng, seedMultiplier, chunkPos);

            if EXPECT_FALSE(rng.nextInt(20) == 0) {
                chunkPositions.emplace_back(chunkPos);
            }
        }
    }

    return chunkPositions;
}


WaterRavineGenerator::RavineShape WaterRavineGenerator::makeRavineShape(RNG &rng) {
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


bool WaterRavineGenerator::carveUnderwaterSegment(ChunkPrimer *chunkPrimer, const Pos2D currentChunk, RNG &rng,
                                                  const DoublePos3D &pos, c_float width, c_float height,
                                                  const RavineShape &shape, const DoublePos3D &origin,
                                                  i8 &originOceanCache) const {
    CarveBox box = getChunkBox(currentChunk, pos, width, height);
    box.y1 = std::clamp(floorInt(pos.y + static_cast<double>(height)) + 1, 1, MAX_CARVE_HEIGHT);
    box.y0 = std::clamp(floorInt(pos.y - static_cast<double>(height)) - 1, 1, box.y1);

    c_auto posX = static_cast<float>(pos.x);
    c_auto posY = static_cast<float>(pos.y);
    c_auto posZ = static_cast<float>(pos.z);
    c_int chunkX = currentChunk.x * 16;
    c_int chunkZ = currentChunk.z * 16;

    for (int x = box.x0; x < box.x1; ++x) {
        c_float dx = (static_cast<float>(x + chunkX) + 0.5F - posX) / width;
        for (int z = box.z0; z < box.z1; ++z) {
            c_float dz = (static_cast<float>(z + chunkZ) + 0.5F - posZ) / width;
            c_float distance = dx * dx + dz * dz;
            if (!(distance < 1.0F)) continue;

            for (int y = std::min(box.y1, SEA_LEVEL_TOP) - 1; y >= box.y0; --y) {
                c_float dy = (static_cast<float>(y) + 0.5F - posY) / height;
                if (!(dy * dy / 6.0F + distance * shape[static_cast<size_t>(y - 1)] < 1.0F)) continue;
                if (!canReplaceUnderwaterBlock(chunkPrimer->getBlockId(x, y, z))) continue;

                if (originOceanCache < 0) {
                    originOceanCache = isOceanAt(origin.x, origin.z) ? 1 : 0;
                }
                if (originOceanCache == 0) return false;

                if (y <= UNDERWATER_LAVA_LEVEL) {
                    chunkPrimer->setBlockId(x, y, z, rng.nextFloat() < 0.25F ? MAGMA_BLOCK_ID : OBSIDIAN_ID);
                } else {
                    floodBlock(chunkPrimer, x, y, z);
                }
            }
        }
    }
    return true;
}


void WaterRavineGenerator::carveRavineLive(ChunkPrimer *chunkPrimer, const Pos2D currentChunk, RNG &rng,
                                           const DoublePos3D &origin, DoublePos3D pos, c_float baseWidth,
                                           float yaw, float pitch, float yawChange, float pitchChange,
                                           c_int startSegment, c_int maxSegment, const RavineShape &shape,
                                           c_bool isSegmentAtCenter, i8 &originOceanCache) const {
    c_float centerX = static_cast<float>(currentChunk.x * 16 + 8);
    c_float centerZ = static_cast<float>(currentChunk.z * 16 + 8);
    c_float limit = baseWidth + 2.0F + 16.0F;
    c_float limitSq = limit * limit;

    for (int i = startSegment; i < maxSegment; ++i) {
        c_float base = realSin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(maxSegment)) * baseWidth + 1.5F;
        c_float widthScale = rng.nextFloat() * 0.25F + 0.75F;
        c_float heightScale = rng.nextFloat() * 0.25F + 0.75F;
        c_float cosPitch = realCos(pitch);
        pos.x += static_cast<double>(realCos(yaw) * cosPitch);
        pos.y += static_cast<double>(realSin(pitch));
        pos.z += static_cast<double>(realSin(yaw) * cosPitch);

        float pitchTurn = rng.nextFloat();
        pitchTurn -= rng.nextFloat();
        pitchTurn = rng.nextFloat() * pitchTurn;
        float yawTurn = rng.nextFloat();
        yawTurn -= rng.nextFloat();
        yawTurn = rng.nextFloat() * yawTurn;

        pitch = pitch * 0.7F + pitchChange * 0.05F;
        yaw += yawChange * 0.05F;
        yawChange = yawChange * 0.5F + yawTurn * 4.0F;
        pitchChange = pitchChange * 0.8F + (pitchTurn + pitchTurn);

        if (!isSegmentAtCenter && rng.nextInt(4) == 0) continue;

        c_float dx = static_cast<float>(pos.x) - centerX;
        c_float dz = static_cast<float>(pos.z) - centerZ;
        c_float left = static_cast<float>(maxSegment - i);
        if (limitSq < dx * dx + dz * dz - left * left) return;

        c_float width = base * widthScale;
        if (!isNearChunk(currentChunk, pos.x, pos.z, width)) continue;
        if (!carveUnderwaterSegment(chunkPrimer, currentChunk, rng, pos, width, base * 3.0F * heightScale,
                                    shape, origin, originOceanCache)) {
            return;
        }
        if (isSegmentAtCenter) return;
    }
}


// ---------------------------------------------------------------------------------------------------------------------
//  Per-chunk carving (ChunkPrimer*)
// ---------------------------------------------------------------------------------------------------------------------


void WaterRavineGenerator::addFeature(ChunkPrimer *chunkPrimer, const Pos2D baseChunk, const Pos2D currentChunk,
                                      MU c_bool accurate) {
    if EXPECT_FALSE(m_rng.nextInt(20) == 0) {
        DoublePos3D pos;
        pos.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));
        c_int maxY = m_rng.nextInt(40) + 8;
        pos.y = static_cast<double>(m_rng.nextInt(maxY) + 20);
        if (static_cast<int>(m_rng.nextInt()) < 1) pos.y += 15.0;
        pos.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));

        float yaw = m_rng.nextFloat() * PI_FLOAT;
        yaw += yaw;
        float pitch = m_rng.nextFloat() - 0.5F;
        pitch = (pitch + pitch) * 0.125F;
        float width = m_rng.nextFloat() * 3.0F;
        width = m_rng.nextFloat() * 3.0F + width;
        if (m_rng.nextFloat() < 0.05F) width += width;
        c_i64 seed = m_rng.nextLongI();

        addTunnel(chunkPrimer, seed, currentChunk, pos, width, yaw, pitch, 0, 0, 3.0);
    }
}


void WaterRavineGenerator::addTunnel(ChunkPrimer *chunkPrimer, c_i64 randomSeed, const Pos2D currentChunk,
                                     DoublePos3D tunnel, c_float angle, float slope, float curvature,
                                     int tunnelStartSegment, int tunnelEndSegment, MU c_double widthMultiplier) {
    RNG rng;
    rng.setSeed(static_cast<u64>(randomSeed));
    const DoublePos3D origin = tunnel;

    if (tunnelEndSegment < 1) {
        constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
        tunnelEndSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    }

    bool isSegmentAtCenter = false;
    if (tunnelStartSegment == -1) {
        tunnelStartSegment = tunnelEndSegment / 2;
        isSegmentAtCenter = true;
    }

    const RavineShape shape = makeRavineShape(rng);
    i8 originOceanCache = -1;
    carveRavineLive(chunkPrimer, currentChunk, rng, origin, tunnel, angle, slope, curvature, 0.0F, 0.0F,
                    tunnelStartSegment, tunnelEndSegment, shape, isSegmentAtCenter, originOceanCache);
}


// ---------------------------------------------------------------------------------------------------------------------
//  Batched multi-chunk carving (precomputed nominal trajectory + per-chunk exact replay with RNG-mutation fallback)
// ---------------------------------------------------------------------------------------------------------------------


void WaterRavineGenerator::addFeature(const CarveChunkGrid &grid, const Pos2D baseChunk, MU c_bool accurate) {
    if (grid.isEmpty()) return;
    if EXPECT_TRUE(m_rng.nextInt(20) != 0) return;

    DoublePos3D pos;
    pos.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));
    c_int maxY = m_rng.nextInt(40) + 8;
    pos.y = static_cast<double>(m_rng.nextInt(maxY) + 20);
    if (static_cast<int>(m_rng.nextInt()) < 1) pos.y += 15.0;
    pos.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));

    float yaw = m_rng.nextFloat() * PI_FLOAT;
    yaw += yaw;
    float pitch = m_rng.nextFloat() - 0.5F;
    pitch = (pitch + pitch) * 0.125F;
    float baseWidth = m_rng.nextFloat() * 3.0F;
    baseWidth = m_rng.nextFloat() * 3.0F + baseWidth;
    if (m_rng.nextFloat() < 0.05F) baseWidth += baseWidth;
    c_i64 seed = m_rng.nextLongI();

    // Underwater ravines do not branch, so non-ocean starts never carve any chunk.
    if (!isOceanAt(pos.x, pos.z)) return;

    const DoublePos3D origin = pos;

    RNG rng;
    rng.setSeed(static_cast<u64>(seed));
    constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
    c_int maxSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    const RavineShape shape = makeRavineShape(rng);

    std::array<RecordedSegment, MAX_TUNNEL_SEGMENTS> segs{};
    int segCount = 0;
    ChunkBounds bounds;

    float yawChange = 0.0F;
    float pitchChange = 0.0F;

    for (int i = 0; i < maxSegment; ++i) {
        c_float base = realSin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(maxSegment)) * baseWidth + 1.5F;
        c_float widthScale = rng.nextFloat() * 0.25F + 0.75F;
        c_float heightScale = rng.nextFloat() * 0.25F + 0.75F;
        c_float cosPitch = realCos(pitch);
        pos.x += static_cast<double>(realCos(yaw) * cosPitch);
        pos.y += static_cast<double>(realSin(pitch));
        pos.z += static_cast<double>(realSin(yaw) * cosPitch);

        float pitchTurn = rng.nextFloat();
        pitchTurn -= rng.nextFloat();
        pitchTurn = rng.nextFloat() * pitchTurn;
        float yawTurn = rng.nextFloat();
        yawTurn -= rng.nextFloat();
        yawTurn = rng.nextFloat() * yawTurn;

        pitch = pitch * 0.7F + pitchChange * 0.05F;
        yaw += yawChange * 0.05F;
        yawChange = yawChange * 0.5F + yawTurn * 4.0F;
        pitchChange = pitchChange * 0.8F + (pitchTurn + pitchTurn);

        if (rng.nextInt(4) == 0) continue;

        c_float width = base * widthScale;
        c_float height = base * 3.0F * heightScale;
        segs[static_cast<size_t>(segCount++)] = {
            pos, width, height, yaw, pitch, yawChange, pitchChange, rng.getSeed(), i
        };
        bounds.includeNear(pos.x, pos.z, width);
    }

    if (bounds.isEmpty()) return;

    c_int minCx = std::max({grid.lower.x, baseChunk.x - CHUNK_RANGE, bounds.minX});
    c_int maxCx = std::min({grid.upper.x, baseChunk.x + CHUNK_RANGE, bounds.maxX});
    c_int minCz = std::max({grid.lower.z, baseChunk.z - CHUNK_RANGE, bounds.minZ});
    c_int maxCz = std::min({grid.upper.z, baseChunk.z + CHUNK_RANGE, bounds.maxZ});
    if (minCx > maxCx || minCz > maxCz) return;

    c_float limit = baseWidth + 2.0F + 16.0F;
    c_float limitSq = limit * limit;
    i8 originOceanCache = 1;

    for (int cx = minCx; cx <= maxCx; ++cx) {
        c_float centerX = static_cast<float>(cx * 16 + 8);
        for (int cz = minCz; cz <= maxCz; ++cz) {
            ChunkPrimer *chunkPrimer = grid.get(cx, cz);
            if (chunkPrimer == nullptr) continue;

            const Pos2D currentChunk(cx, cz);
            c_float centerZ = static_cast<float>(cz * 16 + 8);

            for (int idx = 0; idx < segCount; ++idx) {
                const RecordedSegment &seg = segs[static_cast<size_t>(idx)];
                c_float dx = static_cast<float>(seg.pos.x) - centerX;
                c_float dz = static_cast<float>(seg.pos.z) - centerZ;
                c_float left = static_cast<float>(maxSegment - seg.index);
                if (limitSq < dx * dx + dz * dz - left * left) break;

                if (!isNearChunk(currentChunk, seg.pos.x, seg.pos.z, seg.width)) continue;

                RNG segRng = RNG::ConstructWithoutSetSeed(seg.rngSeedAfterStep);
                carveUnderwaterSegment(chunkPrimer, currentChunk, segRng, seg.pos, seg.width, seg.height,
                                       shape, origin, originOceanCache);

                if (segRng.getSeed() != seg.rngSeedAfterStep) {
                    carveRavineLive(chunkPrimer, currentChunk, segRng, origin, seg.pos, baseWidth,
                                    seg.yawAfter, seg.pitchAfter, seg.yawChangeAfter, seg.pitchChangeAfter,
                                    seg.index + 1, maxSegment, shape, false, originOceanCache);
                    break;
                }
            }
        }
    }
}


void WaterRavineGenerator::addFeature(World &worldIn, const Pos2D baseChunk, c_bool accurate) {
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
