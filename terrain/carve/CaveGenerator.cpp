#include "CaveGenerator.hpp"

#include "common/MathHelper.hpp"
#include "common/constants.hpp"
#include "lce/blocks/__include.hpp"

using namespace lce::blocks;


MU Pos2DVec_t CaveGenerator::getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper) {
    RNG rng;
    const Pos2DTemplate<i64> seedMultiplier = getSeedMultiplier(g);

    Pos2DVec_t chunkPositions;
    c_int sizeChecked = std::abs(upper.x - lower.x) * std::abs(upper.z - lower.z);
    const auto reserveSize = static_cast<size_t>(static_cast<float>(sizeChecked) * RESERVE_MULTIPLIER / 15.0F + 4);
    chunkPositions.reserve(reserveSize);

    lower = lower - CHUNK_RANGE;
    upper = upper + CHUNK_RANGE;

    Pos2D chunkPos;
    for (chunkPos.x = lower.x; chunkPos.x <= upper.x; ++chunkPos.x) {
        for (chunkPos.z = lower.z; chunkPos.z <= upper.z; ++chunkPos.z) {
            CaveGenerator::setupRNG(g, rng, seedMultiplier, chunkPos);

            int tunnelCount = rng.nextInt(40);
            tunnelCount = rng.nextInt(tunnelCount + 1);
            tunnelCount = rng.nextInt(tunnelCount + 1);

            if EXPECT_FALSE(rng.nextInt(15) == 0 && tunnelCount > 0) {
                chunkPositions.emplace_back(chunkPos.asType<int>());
            }
        }
    }

    return chunkPositions;
}


bool CaveGenerator::canReplaceBlock(c_u16 blockAt, c_u16 blockAbove) {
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


bool CaveGenerator::isOriginOcean(const RecordedBranch &branch) const {
    if (branch.originOcean < 0) {
        branch.originOcean = isOceanAt(branch.origin.x, branch.origin.z) ? 1 : 0;
    }
    return branch.originOcean != 0;
}


void CaveGenerator::carveSegment(ChunkPrimer *chunkPrimer, const Pos2D currentChunk, const DoublePos3D &pos,
                                 c_double width, c_double height, c_int yScaleOffset, c_bool checkOcean) const {
    const CarveBox box = getChunkBox(currentChunk, pos, width, height);
    bool isOceanChecked = !checkOcean;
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
                c_double dy = (static_cast<double>(y - yScaleOffset) + 0.5 - pos.y) / height;
                if (dy <= -0.7 || distance + dy * dy >= 1.0) continue;

                c_u16 block = chunkPrimer->getBlockId(x, y, z);
                if (block == GRASS_ID || block == MYCELIUM_ID) isTopBlock = true;
                if (!canReplaceBlock(block, chunkPrimer->getBlockId(x, y + 1, z))) continue;

                if (!isOceanChecked) {
                    isOceanChecked = true;
                    if (isOceanAt(pos.x, pos.z)) return;
                }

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


void CaveGenerator::addFeature(ChunkPrimer *chunkPrimer, const Pos2D baseChunk, const Pos2D currentChunk,
                               c_bool accurate) {
    int tunnelCount = m_rng.nextInt(40);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);

    if EXPECT_TRUE(m_rng.nextInt(15) != 0) { return; }

    for (int currentTunnel = 0; currentTunnel < tunnelCount; ++currentTunnel) {
        DoublePos3D tunnelStart;
        tunnelStart.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));
        c_int maxY = m_rng.nextInt(120) + 8;
        tunnelStart.y = static_cast<double>(m_rng.nextInt(maxY));
        tunnelStart.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));

        int segmentCount = 1;
        if (m_rng.nextInt(4) == 0) {
            c_i64 roomSeed = m_rng.nextLongI();
            addRoom(chunkPrimer, roomSeed, currentChunk, tunnelStart, m_rng, accurate);
            segmentCount += m_rng.nextInt(4);
        }

        for (int currentSegment = 0; currentSegment < segmentCount; ++currentSegment) {
            c_float yaw = m_rng.nextFloat() * (PI_FLOAT * 2.0F);
            c_float pitch = (m_rng.nextFloat() - 0.5F) * 2.0F / 8.0F;
            float tunnelWidth = m_rng.nextFloat() * 2.0F;
            tunnelWidth += m_rng.nextFloat();

            if (m_rng.nextInt(10) == 0) {
                c_float a = m_rng.nextFloat();
                c_float b = m_rng.nextFloat();
                tunnelWidth *= a * b * 3.0F + 1.0F;
            }

            c_i64 seed = m_rng.nextLongI();
            addTunnel(chunkPrimer, seed, currentChunk, tunnelStart, tunnelWidth, yaw, pitch, 0, 0, 1.0, accurate);
        }
    }
}


void CaveGenerator::addRoom(ChunkPrimer *chunkPrimer, c_i64 seedModifier, const Pos2D currentChunk,
                            const DoublePos3D &roomStart, RNG &rng, c_bool accurate) {
    c_float width = 1.0F + rng.nextFloat() * 6.0F;
    addTunnel(chunkPrimer, seedModifier, currentChunk, roomStart, width, 0.0F, 0.0F, -1, 0, 0.5, accurate);
}


void CaveGenerator::addTunnel(ChunkPrimer *chunkPrimer, c_i64 theSeedModifier, const Pos2D currentChunk,
                              DoublePos3D startPos, c_float theWidth, float theDirection, float theSlope,
                              int theCurrentSegment, int theMaxSegment, c_double theHeightMultiplier,
                              c_bool accurate) {
    const DoublePos3D origin = startPos;
    c_double centerX = currentChunk.x * 16 + 8;
    c_double centerZ = currentChunk.z * 16 + 8;

    float directionModifier = 0.0F;
    float slopeModifier = 0.0F;
    RNG rng;
    rng.setSeed(static_cast<u64>(theSeedModifier));

    if (theMaxSegment <= 0) {
        constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
        theMaxSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    }

    bool isRoom = false;
    if (theCurrentSegment == -1) {
        theCurrentSegment = theMaxSegment / 2;
        isRoom = true;
    }

    c_int splitPoint = rng.nextInt(theMaxSegment / 2) + theMaxSegment / 4;
    c_float pitchScale = rng.nextInt(6) == 0 ? 0.92F : 0.7F;
    c_bool aquatic = hasAquaticCaves(m_g->getLCEVersion());
    c_bool checkOcean = accurate && aquatic;
    c_int yScaleOffset = aquatic ? 1 : 0;

    for (int i = theCurrentSegment; i < theMaxSegment; ++i) {
        c_double adjustedWidth = 1.5 + static_cast<double>(
            MathHelper::sin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(theMaxSegment)) * theWidth);
        c_double adjustedHeight = adjustedWidth * theHeightMultiplier;

        c_float directionCos = MathHelper::cos(theSlope);
        startPos.x += static_cast<double>(MathHelper::cos(theDirection) * directionCos);
        startPos.y += static_cast<double>(MathHelper::sin(theSlope));
        startPos.z += static_cast<double>(MathHelper::sin(theDirection) * directionCos);

        c_float p1 = rng.nextFloat();
        c_float p2 = rng.nextFloat();
        c_float p3 = rng.nextFloat();
        c_float y1 = rng.nextFloat();
        c_float y2 = rng.nextFloat();
        c_float y3 = rng.nextFloat();

        theSlope = theSlope * pitchScale + slopeModifier * 0.1F;
        slopeModifier = slopeModifier * 0.9F + (p1 - p2) * p3 * 2.0F;

        theDirection += directionModifier * 0.1F;
        directionModifier = directionModifier * 0.75F + (y1 - y2) * y3 * 4.0F;

        if (!isRoom && i == splitPoint && theWidth > 1.0F && theMaxSegment > 0) {
            float tunnelWidth1, tunnelWidth2;
            i64 seedModifier1, seedModifier2;

            if (lce::isXbox(m_g->getConsole())) {
                tunnelWidth1 = rng.nextFloat();
                seedModifier1 = rng.nextLongI();
                tunnelWidth2 = rng.nextFloat();
                seedModifier2 = rng.nextLongI();
            } else {
                seedModifier1 = rng.nextLongI();
                tunnelWidth1 = rng.nextFloat();
                seedModifier2 = rng.nextLongI();
                tunnelWidth2 = rng.nextFloat();
            }
            addTunnel(chunkPrimer, seedModifier1, currentChunk, startPos, tunnelWidth1 * 0.5F + 0.5F,
                      theDirection - HALF_PI_FLOAT, theSlope / 3.0F, i, theMaxSegment, 1.0, accurate);
            addTunnel(chunkPrimer, seedModifier2, currentChunk, startPos, tunnelWidth2 * 0.5F + 0.5F,
                      theDirection + HALF_PI_FLOAT, theSlope / 3.0F, i, theMaxSegment, 1.0, accurate);
            return;
        }

        if (!isRoom && rng.nextInt(4) == 0) continue;

        c_double dx = startPos.x - centerX;
        c_double dz = startPos.z - centerZ;
        c_double left = static_cast<double>(theMaxSegment - i);
        c_double limit = static_cast<double>(theWidth + 18.0F);
        if (dx * dx + dz * dz - left * left > limit * limit) return;

        if (!isNearChunk(currentChunk, startPos.x, startPos.z, adjustedWidth)) continue;
        if (isTouchingWater(chunkPrimer, getChunkBox(currentChunk, startPos, adjustedWidth, adjustedHeight))) continue;
        if (checkOcean && isOceanAt(origin.x, origin.z)) return;

        carveSegment(chunkPrimer, currentChunk, startPos, adjustedWidth, adjustedHeight, yScaleOffset, checkOcean);
        if (isRoom) return;
    }
}


// ---------------------------------------------------------------------------------------------------------------------
//  Batched multi-chunk carving (precomputed trajectory + per-chunk exact replay)
// ---------------------------------------------------------------------------------------------------------------------


void CaveGenerator::recordBranch(RecordedBranch &out, c_i64 seedModifier, DoublePos3D startPos, c_float width,
                                 float yaw, float pitch, int startSegment, int maxSegment, c_double heightScale,
                                 c_bool allowSplit, RecordedBranch *outBranches, bool &outHasBranches) const {
    out.origin = startPos;
    out.baseWidth = width;
    out.segCount = 0;
    out.originOcean = -1;
    out.bounds = {};

    RNG rng;
    rng.setSeed(static_cast<u64>(seedModifier));

    if (maxSegment <= 0) {
        constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
        maxSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    }
    out.maxSegment = maxSegment;

    out.isRoom = (startSegment == -1);
    if (out.isRoom) {
        startSegment = maxSegment / 2;
    }

    c_int splitPoint = rng.nextInt(maxSegment / 2) + maxSegment / 4;
    c_float pitchScale = rng.nextInt(6) == 0 ? 0.92F : 0.7F;

    float yawChange = 0.0F;
    float pitchChange = 0.0F;

    for (int i = startSegment; i < maxSegment; ++i) {
        c_double adjustedWidth = 1.5 + static_cast<double>(
            MathHelper::sin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(maxSegment)) * width);
        c_double adjustedHeight = adjustedWidth * heightScale;

        c_float cosPitch = MathHelper::cos(pitch);
        startPos.x += static_cast<double>(MathHelper::cos(yaw) * cosPitch);
        startPos.y += static_cast<double>(MathHelper::sin(pitch));
        startPos.z += static_cast<double>(MathHelper::sin(yaw) * cosPitch);

        c_float p1 = rng.nextFloat();
        c_float p2 = rng.nextFloat();
        c_float p3 = rng.nextFloat();
        c_float y1 = rng.nextFloat();
        c_float y2 = rng.nextFloat();
        c_float y3 = rng.nextFloat();

        pitch = pitch * pitchScale + pitchChange * 0.1F;
        pitchChange = pitchChange * 0.9F + (p1 - p2) * p3 * 2.0F;

        yaw += yawChange * 0.1F;
        yawChange = yawChange * 0.75F + (y1 - y2) * y3 * 4.0F;

        if (!out.isRoom && i == splitPoint && width > 1.0F && maxSegment > 0) {
            if (allowSplit && outBranches != nullptr) {
                float w1, w2;
                i64 s1, s2;
                if (lce::isXbox(m_g->getConsole())) {
                    w1 = rng.nextFloat();
                    s1 = rng.nextLongI();
                    w2 = rng.nextFloat();
                    s2 = rng.nextLongI();
                } else {
                    s1 = rng.nextLongI();
                    w1 = rng.nextFloat();
                    s2 = rng.nextLongI();
                    w2 = rng.nextFloat();
                }
                bool dummy = false;
                recordBranch(outBranches[0], s1, startPos, w1 * 0.5F + 0.5F,
                             yaw - HALF_PI_FLOAT, pitch / 3.0F, i, maxSegment, 1.0, false, nullptr, dummy);
                recordBranch(outBranches[1], s2, startPos, w2 * 0.5F + 0.5F,
                             yaw + HALF_PI_FLOAT, pitch / 3.0F, i, maxSegment, 1.0, false, nullptr, dummy);
                outHasBranches = true;
            }
            return;
        }

        if (!out.isRoom && rng.nextInt(4) == 0) continue;

        out.segs[static_cast<size_t>(out.segCount++)] = {startPos, adjustedWidth, adjustedHeight, i};
        out.bounds.includeNear(startPos.x, startPos.z, adjustedWidth);
    }
}


void CaveGenerator::replayBranch(ChunkPrimer *chunkPrimer, const Pos2D currentChunk, const RecordedBranch &branch,
                                 c_int yScaleOffset, c_bool checkOcean) const {
    c_double centerX = currentChunk.x * 16 + 8;
    c_double centerZ = currentChunk.z * 16 + 8;
    c_double limit = static_cast<double>(branch.baseWidth + 18.0F);
    c_double limitSq = limit * limit;

    for (int idx = 0; idx < branch.segCount; ++idx) {
        const RecordedSegment &seg = branch.segs[static_cast<size_t>(idx)];
        c_double dx = seg.pos.x - centerX;
        c_double dz = seg.pos.z - centerZ;
        c_double left = static_cast<double>(branch.maxSegment - seg.index);
        if (dx * dx + dz * dz - left * left > limitSq) return;

        if (!isNearChunk(currentChunk, seg.pos.x, seg.pos.z, seg.width)) continue;
        if (isTouchingWater(chunkPrimer, getChunkBox(currentChunk, seg.pos, seg.width, seg.height))) continue;
        if (checkOcean && isOriginOcean(branch)) return;

        carveSegment(chunkPrimer, currentChunk, seg.pos, seg.width, seg.height, yScaleOffset, checkOcean);
        if (branch.isRoom) return;
    }
}


void CaveGenerator::replayTunnel(const CarveChunkGrid &grid, const Pos2D baseChunk, const RecordedTunnel &tunnel,
                                 c_int yScaleOffset, c_bool checkOcean) const {
    if (tunnel.subtreeBounds.isEmpty()) return;

    c_int minCx = std::max({grid.lower.x, baseChunk.x - CHUNK_RANGE, tunnel.subtreeBounds.minX});
    c_int maxCx = std::min({grid.upper.x, baseChunk.x + CHUNK_RANGE, tunnel.subtreeBounds.maxX});
    c_int minCz = std::max({grid.lower.z, baseChunk.z - CHUNK_RANGE, tunnel.subtreeBounds.minZ});
    c_int maxCz = std::min({grid.upper.z, baseChunk.z + CHUNK_RANGE, tunnel.subtreeBounds.maxZ});
    if (minCx > maxCx || minCz > maxCz) return;

    const RecordedBranch &trunk = tunnel.trunk;
    c_double limit = static_cast<double>(trunk.baseWidth + 18.0F);
    c_double limitSq = limit * limit;

    for (int cx = minCx; cx <= maxCx; ++cx) {
        c_double centerX = cx * 16 + 8;
        for (int cz = minCz; cz <= maxCz; ++cz) {
            ChunkPrimer *chunkPrimer = grid.get(cx, cz);
            if (chunkPrimer == nullptr) continue;

            const Pos2D currentChunk(cx, cz);
            c_double centerZ = cz * 16 + 8;
            bool aborted = false;

            for (int idx = 0; idx < trunk.segCount; ++idx) {
                const RecordedSegment &seg = trunk.segs[static_cast<size_t>(idx)];
                c_double dx = seg.pos.x - centerX;
                c_double dz = seg.pos.z - centerZ;
                c_double left = static_cast<double>(trunk.maxSegment - seg.index);
                if (dx * dx + dz * dz - left * left > limitSq) {
                    aborted = true;
                    break;
                }

                if (!isNearChunk(currentChunk, seg.pos.x, seg.pos.z, seg.width)) continue;
                if (isTouchingWater(chunkPrimer, getChunkBox(currentChunk, seg.pos, seg.width, seg.height))) continue;
                if (checkOcean && isOriginOcean(trunk)) {
                    aborted = true;
                    break;
                }

                carveSegment(chunkPrimer, currentChunk, seg.pos, seg.width, seg.height, yScaleOffset, checkOcean);
                if (trunk.isRoom) {
                    aborted = true;
                    break;
                }
            }

            if (!aborted && tunnel.hasBranches) {
                if (tunnel.branches[0].bounds.contains(cx, cz)) {
                    replayBranch(chunkPrimer, currentChunk, tunnel.branches[0], yScaleOffset, checkOcean);
                }
                if (tunnel.branches[1].bounds.contains(cx, cz)) {
                    replayBranch(chunkPrimer, currentChunk, tunnel.branches[1], yScaleOffset, checkOcean);
                }
            }
        }
    }
}


void CaveGenerator::addFeature(const CarveChunkGrid &grid, const Pos2D baseChunk, c_bool accurate) {
    if (grid.isEmpty()) return;

    int tunnelCount = m_rng.nextInt(40);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);

    if EXPECT_TRUE(m_rng.nextInt(15) != 0) { return; }

    c_bool aquatic = hasAquaticCaves(m_g->getLCEVersion());
    c_bool checkOcean = accurate && aquatic;
    c_int yScaleOffset = aquatic ? 1 : 0;

    RecordedTunnel recorded;

    for (int currentTunnel = 0; currentTunnel < tunnelCount; ++currentTunnel) {
        DoublePos3D tunnelStart;
        tunnelStart.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));
        c_int maxY = m_rng.nextInt(120) + 8;
        tunnelStart.y = static_cast<double>(m_rng.nextInt(maxY));
        tunnelStart.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));

        int segmentCount = 1;
        if (m_rng.nextInt(4) == 0) {
            c_i64 roomSeed = m_rng.nextLongI();
            c_float roomWidth = 1.0F + m_rng.nextFloat() * 6.0F;
            recorded.hasBranches = false;
            recordBranch(recorded.trunk, roomSeed, tunnelStart, roomWidth, 0.0F, 0.0F, -1, 0, 0.5,
                         false, nullptr, recorded.hasBranches);
            recorded.subtreeBounds = recorded.trunk.bounds;
            replayTunnel(grid, baseChunk, recorded, yScaleOffset, checkOcean);
            segmentCount += m_rng.nextInt(4);
        }

        for (int currentSegment = 0; currentSegment < segmentCount; ++currentSegment) {
            c_float yaw = m_rng.nextFloat() * (PI_FLOAT * 2.0F);
            c_float pitch = (m_rng.nextFloat() - 0.5F) * 2.0F / 8.0F;
            float tunnelWidth = m_rng.nextFloat() * 2.0F;
            tunnelWidth += m_rng.nextFloat();

            if (m_rng.nextInt(10) == 0) {
                c_float a = m_rng.nextFloat();
                c_float b = m_rng.nextFloat();
                tunnelWidth *= a * b * 3.0F + 1.0F;
            }

            c_i64 seed = m_rng.nextLongI();
            recorded.hasBranches = false;
            recordBranch(recorded.trunk, seed, tunnelStart, tunnelWidth, yaw, pitch, 0, 0, 1.0,
                         true, recorded.branches.data(), recorded.hasBranches);
            recorded.subtreeBounds = recorded.trunk.bounds;
            if (recorded.hasBranches) {
                recorded.subtreeBounds.merge(recorded.branches[0].bounds);
                recorded.subtreeBounds.merge(recorded.branches[1].bounds);
            }
            replayTunnel(grid, baseChunk, recorded, yScaleOffset, checkOcean);
        }
    }
}


void CaveGenerator::addFeature(World &worldIn, const Pos2D baseChunk, c_bool accurate) {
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
