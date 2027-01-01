#include "WaterCaveGenerator.hpp"

#include <algorithm>

#include "common/constants.hpp"
#include "lce/blocks/__include.hpp"

using namespace lce::blocks;


MU Pos2DVec_t WaterCaveGenerator::getStartingChunks(const Generator *g, Pos2D lower, Pos2D upper) {
    Pos2DVec_t chunkPositions;
    c_int sizeChecked = std::abs(upper.x - lower.x) * std::abs(upper.z - lower.z);
    const auto reserveSize = static_cast<size_t>(static_cast<float>(sizeChecked) * RESERVE_MULTIPLIER / 15.0F + 4);
    chunkPositions.reserve(reserveSize);

    lower = lower - CHUNK_RANGE;
    upper = upper + CHUNK_RANGE;

    RNG rng;
    const Pos2D seedMultiplier = getSeedMultiplier(g);

    Pos2D chunkPos;
    for (chunkPos.x = lower.x; chunkPos.x <= upper.x; ++chunkPos.x) {
        for (chunkPos.z = lower.z; chunkPos.z <= upper.z; ++chunkPos.z) {
            setupRNG(g, rng, seedMultiplier, chunkPos);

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


bool WaterCaveGenerator::carveUnderwaterSegment(ChunkPrimer *chunkPrimer, const Pos2D currentChunk, RNG &rng,
                                                const DoublePos3D &pos, c_float width, c_float height,
                                                const DoublePos3D &origin, i8 &originOceanCache) const {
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
                if (!(static_cast<double>(dy) > -0.7 && dy * dy + distance < 1.0F)) continue;
                if (!canReplaceUnderwaterBlock(chunkPrimer->getBlockId(x, y, z))) continue;

                if (originOceanCache < 0) {
                    originOceanCache = isOceanAt(origin.x, origin.z) ? 1 : 0;
                }
                if (originOceanCache == 0) return false;

                if (y == UNDERWATER_LAVA_LEVEL) {
                    chunkPrimer->setBlockId(x, y, z, rng.nextFloat() < 0.25F ? MAGMA_BLOCK_ID : OBSIDIAN_ID);
                } else if (y < UNDERWATER_LAVA_LEVEL) {
                    chunkPrimer->setBlockId(x, y, z, STILL_LAVA_ID);
                } else {
                    floodBlock(chunkPrimer, x, y, z);
                }
            }
        }
    }
    return true;
}


void WaterCaveGenerator::carveTunnelLive(ChunkPrimer *chunkPrimer, const Pos2D currentChunk, RNG &rng,
                                         const DoublePos3D &origin, DoublePos3D pos, c_float baseWidth,
                                         float yaw, float pitch, float yawChange, float pitchChange,
                                         c_int startSegment, c_int maxSegment, c_double heightScale,
                                         c_int splitPoint, c_float pitchScale, c_bool isRoom,
                                         i8 &originOceanCache) const {
    c_float centerX = static_cast<float>(currentChunk.x * 16 + 8);
    c_float centerZ = static_cast<float>(currentChunk.z * 16 + 8);
    c_float limit = baseWidth + 2.0F + 16.0F;
    c_float limitSq = limit * limit;

    for (int i = startSegment; i < maxSegment; ++i) {
        c_float width = realSin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(maxSegment)) * baseWidth + 1.5F;
        c_float height = width * static_cast<float>(heightScale);
        c_float cosPitch = realCos(pitch);
        pos.x += static_cast<double>(cosPitch * realCos(yaw));
        pos.y += static_cast<double>(realSin(pitch));
        pos.z += static_cast<double>(cosPitch * realSin(yaw));

        float pitchTurn = rng.nextFloat();
        pitchTurn -= rng.nextFloat();
        pitchTurn = rng.nextFloat() * pitchTurn;
        float yawTurn = rng.nextFloat();
        yawTurn -= rng.nextFloat();
        yawTurn = rng.nextFloat() * yawTurn;

        pitch = pitch * pitchScale + pitchChange * 0.1F;
        yaw += yawChange * 0.1F;
        yawChange = yawChange * 0.75F + yawTurn * 4.0F;
        pitchChange = pitchChange * 0.9F + (pitchTurn + pitchTurn);

        if (!isRoom) {
            if (baseWidth > 1.0F && i == splitPoint) {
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
                const_cast<WaterCaveGenerator *>(this)->addTunnel(
                    chunkPrimer, s1, currentChunk, pos, w1 * 0.5F + 0.5F,
                    yaw - HALF_PI_FLOAT, pitch / 3.0F, i, maxSegment, 1.0);
                const_cast<WaterCaveGenerator *>(this)->addTunnel(
                    chunkPrimer, s2, currentChunk, pos, w2 * 0.5F + 0.5F,
                    yaw + HALF_PI_FLOAT, pitch / 3.0F, i, maxSegment, 1.0);
                return;
            }
            if (rng.nextInt(4) == 0) continue;
        }

        c_float dx = static_cast<float>(pos.x) - centerX;
        c_float dz = static_cast<float>(pos.z) - centerZ;
        c_float left = static_cast<float>(maxSegment - i);
        if (limitSq < dx * dx + dz * dz - left * left) return;
        if (!isNearChunk(currentChunk, pos.x, pos.z, width)) continue;
        if (!carveUnderwaterSegment(chunkPrimer, currentChunk, rng, pos, width, height, origin, originOceanCache)) {
            return;
        }
        if (isRoom) return;
    }
}


// ---------------------------------------------------------------------------------------------------------------------
//  Per-chunk carving (ChunkPrimer*)
// ---------------------------------------------------------------------------------------------------------------------


void WaterCaveGenerator::addFeature(ChunkPrimer *chunkPrimer, const Pos2D baseChunk, const Pos2D currentChunk,
                                    MU c_bool accurate) {
    int tunnelCount = m_rng.nextInt(40);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);

    if EXPECT_TRUE(m_rng.nextInt(15) != 0) { return; }

    for (int currentTunnel = 0; currentTunnel < tunnelCount; ++currentTunnel) {
        DoublePos3D pos; // Z, Y, X order for underwater caves
        pos.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));
        c_int maxY = m_rng.nextInt(120) + 8;
        pos.y = static_cast<double>(m_rng.nextInt(maxY));
        pos.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));

        int segmentCount = 1;
        if (m_rng.nextInt(4) == 0) {
            c_i64 roomSeed = m_rng.nextLongI();
            addRoom(roomSeed, currentChunk, chunkPrimer, pos, m_rng);
            segmentCount += m_rng.nextInt(4);
        }

        for (int currentSegment = 0; currentSegment < segmentCount; ++currentSegment) {
            float yaw = m_rng.nextFloat() * PI_FLOAT;
            yaw += yaw;
            float pitch = m_rng.nextFloat() - 0.5F;
            pitch = (pitch + pitch) * 0.125F;
            float width = m_rng.nextFloat();
            width += width;
            width = m_rng.nextFloat() + width;
            c_i64 seed = m_rng.nextLongI();

            addTunnel(chunkPrimer, seed, currentChunk, pos, width, yaw, pitch, 0, 0, 1.0);
        }
    }
}


void WaterCaveGenerator::addRoom(c_i64 seedModifier, const Pos2D target, ChunkPrimer *chunkPrimer,
                                 const DoublePos3D &roomStart, RNG &rng) {
    c_float width = rng.nextFloat() * 6.0F + 1.0F;
    addTunnel(chunkPrimer, seedModifier, target, roomStart, width, 0.0F, 0.0F, -1, 0, 0.5);
}


void WaterCaveGenerator::addTunnel(ChunkPrimer *chunkPrimer, c_i64 seedModifier, const Pos2D chunk, DoublePos3D start,
                                   c_float tunnelWidth, float tunnelDirection, float tunnelSlope,
                                   int currentTunnelSegment, int maxTunnelSegment, c_double tunnelHeightMultiplier) {
    RNG rng;
    rng.setSeed(static_cast<u64>(seedModifier));
    const DoublePos3D origin = start;

    if (maxTunnelSegment < 1) {
        constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
        maxTunnelSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    }

    bool isRoom = false;
    if (currentTunnelSegment == -1) {
        currentTunnelSegment = maxTunnelSegment / 2;
        isRoom = true;
    }

    c_int splitPoint = rng.nextInt(maxTunnelSegment / 2) + maxTunnelSegment / 4;
    c_float pitchScale = rng.nextInt(6) == 0 ? 0.92F : 0.7F;

    i8 originOceanCache = -1;
    carveTunnelLive(chunkPrimer, chunk, rng, origin, start, tunnelWidth, tunnelDirection, tunnelSlope, 0.0F, 0.0F,
                    currentTunnelSegment, maxTunnelSegment, tunnelHeightMultiplier, splitPoint, pitchScale, isRoom,
                    originOceanCache);
}


// ---------------------------------------------------------------------------------------------------------------------
//  Batched multi-chunk carving (precomputed nominal trajectory + per-chunk exact replay with RNG-mutation fallback)
// ---------------------------------------------------------------------------------------------------------------------


void WaterCaveGenerator::recordBranch(RecordedBranch &out, c_i64 seedModifier, DoublePos3D startPos, c_float width,
                                      float yaw, float pitch, int startSegment, int maxSegment, c_double heightScale,
                                      c_bool allowSplit, RecordedBranch *outBranches, bool &outHasBranches) const {
    out.origin = startPos;
    out.baseWidth = width;
    out.heightScale = heightScale;
    out.segCount = 0;
    out.originOcean = -1;
    out.bounds = {};

    RNG rng;
    rng.setSeed(static_cast<u64>(seedModifier));

    if (maxSegment < 1) {
        constexpr int RANDOM_RANGE = MAX_TUNNEL_SEGMENTS / 4;
        maxSegment = MAX_TUNNEL_SEGMENTS - rng.nextInt(RANDOM_RANGE);
    }
    out.maxSegment = maxSegment;

    out.isRoom = (startSegment == -1);
    if (out.isRoom) {
        startSegment = maxSegment / 2;
    }

    out.splitPoint = rng.nextInt(maxSegment / 2) + maxSegment / 4;
    out.pitchScale = rng.nextInt(6) == 0 ? 0.92F : 0.7F;

    float yawChange = 0.0F;
    float pitchChange = 0.0F;

    for (int i = startSegment; i < maxSegment; ++i) {
        c_float segWidth = realSin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(maxSegment)) * width + 1.5F;
        c_float segHeight = segWidth * static_cast<float>(heightScale);
        c_float cosPitch = realCos(pitch);
        startPos.x += static_cast<double>(cosPitch * realCos(yaw));
        startPos.y += static_cast<double>(realSin(pitch));
        startPos.z += static_cast<double>(cosPitch * realSin(yaw));

        float pitchTurn = rng.nextFloat();
        pitchTurn -= rng.nextFloat();
        pitchTurn = rng.nextFloat() * pitchTurn;
        float yawTurn = rng.nextFloat();
        yawTurn -= rng.nextFloat();
        yawTurn = rng.nextFloat() * yawTurn;

        pitch = pitch * out.pitchScale + pitchChange * 0.1F;
        yaw += yawChange * 0.1F;
        yawChange = yawChange * 0.75F + yawTurn * 4.0F;
        pitchChange = pitchChange * 0.9F + (pitchTurn + pitchTurn);

        if (!out.isRoom) {
            if (width > 1.0F && i == out.splitPoint) {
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
            if (rng.nextInt(4) == 0) continue;
        }

        out.segs[static_cast<size_t>(out.segCount++)] = {
            startPos, segWidth, segHeight, yaw, pitch, yawChange, pitchChange, rng.getSeed(), i
        };
        out.bounds.includeNear(startPos.x, startPos.z, segWidth);
    }
}


void WaterCaveGenerator::replayBranch(ChunkPrimer *chunkPrimer, const Pos2D currentChunk,
                                      const RecordedBranch &branch) const {
    c_float centerX = static_cast<float>(currentChunk.x * 16 + 8);
    c_float centerZ = static_cast<float>(currentChunk.z * 16 + 8);
    c_float limit = branch.baseWidth + 2.0F + 16.0F;
    c_float limitSq = limit * limit;

    for (int idx = 0; idx < branch.segCount; ++idx) {
        const RecordedSegment &seg = branch.segs[static_cast<size_t>(idx)];
        c_float dx = static_cast<float>(seg.pos.x) - centerX;
        c_float dz = static_cast<float>(seg.pos.z) - centerZ;
        c_float left = static_cast<float>(branch.maxSegment - seg.index);
        if (limitSq < dx * dx + dz * dz - left * left) return;

        if (!isNearChunk(currentChunk, seg.pos.x, seg.pos.z, seg.width)) continue;

        RNG segRng = RNG::ConstructWithoutSetSeed(seg.rngSeedAfterStep);
        if (!carveUnderwaterSegment(chunkPrimer, currentChunk, segRng, seg.pos, seg.width, seg.height,
                                    branch.origin, branch.originOcean)) {
            return;
        }
        if (branch.isRoom) return;

        if (segRng.getSeed() != seg.rngSeedAfterStep) {
            carveTunnelLive(chunkPrimer, currentChunk, segRng, branch.origin, seg.pos, branch.baseWidth,
                            seg.yawAfter, seg.pitchAfter, seg.yawChangeAfter, seg.pitchChangeAfter,
                            seg.index + 1, branch.maxSegment, branch.heightScale, branch.splitPoint,
                            branch.pitchScale, branch.isRoom, branch.originOcean);
            return;
        }
    }
}


void WaterCaveGenerator::replayTunnel(const CarveChunkGrid &grid, const Pos2D baseChunk,
                                      const RecordedTunnel &tunnel) const {
    if (tunnel.subtreeBounds.isEmpty()) return;

    c_int minCx = std::max({grid.lower.x, baseChunk.x - CHUNK_RANGE, tunnel.subtreeBounds.minX});
    c_int maxCx = std::min({grid.upper.x, baseChunk.x + CHUNK_RANGE, tunnel.subtreeBounds.maxX});
    c_int minCz = std::max({grid.lower.z, baseChunk.z - CHUNK_RANGE, tunnel.subtreeBounds.minZ});
    c_int maxCz = std::min({grid.upper.z, baseChunk.z + CHUNK_RANGE, tunnel.subtreeBounds.maxZ});
    if (minCx > maxCx || minCz > maxCz) return;

    const RecordedBranch &trunk = tunnel.trunk;
    c_float limit = trunk.baseWidth + 2.0F + 16.0F;
    c_float limitSq = limit * limit;

    for (int cx = minCx; cx <= maxCx; ++cx) {
        c_float centerX = static_cast<float>(cx * 16 + 8);
        for (int cz = minCz; cz <= maxCz; ++cz) {
            ChunkPrimer *chunkPrimer = grid.get(cx, cz);
            if (chunkPrimer == nullptr) continue;

            const Pos2D currentChunk(cx, cz);
            c_float centerZ = static_cast<float>(cz * 16 + 8);
            bool finished = false;

            for (int idx = 0; idx < trunk.segCount; ++idx) {
                const RecordedSegment &seg = trunk.segs[static_cast<size_t>(idx)];
                c_float dx = static_cast<float>(seg.pos.x) - centerX;
                c_float dz = static_cast<float>(seg.pos.z) - centerZ;
                c_float left = static_cast<float>(trunk.maxSegment - seg.index);
                if (limitSq < dx * dx + dz * dz - left * left) {
                    finished = true;
                    break;
                }

                if (!isNearChunk(currentChunk, seg.pos.x, seg.pos.z, seg.width)) continue;

                RNG segRng = RNG::ConstructWithoutSetSeed(seg.rngSeedAfterStep);
                if (!carveUnderwaterSegment(chunkPrimer, currentChunk, segRng, seg.pos, seg.width, seg.height,
                                            trunk.origin, trunk.originOcean)) {
                    finished = true;
                    break;
                }
                if (trunk.isRoom) {
                    finished = true;
                    break;
                }

                if (segRng.getSeed() != seg.rngSeedAfterStep) {
                    carveTunnelLive(chunkPrimer, currentChunk, segRng, trunk.origin, seg.pos, trunk.baseWidth,
                                    seg.yawAfter, seg.pitchAfter, seg.yawChangeAfter, seg.pitchChangeAfter,
                                    seg.index + 1, trunk.maxSegment, trunk.heightScale, trunk.splitPoint,
                                    trunk.pitchScale, trunk.isRoom, trunk.originOcean);
                    finished = true;
                    break;
                }
            }

            if (!finished && tunnel.hasBranches) {
                if (tunnel.branches[0].bounds.contains(cx, cz)) {
                    replayBranch(chunkPrimer, currentChunk, tunnel.branches[0]);
                }
                if (tunnel.branches[1].bounds.contains(cx, cz)) {
                    replayBranch(chunkPrimer, currentChunk, tunnel.branches[1]);
                }
            }
        }
    }
}


void WaterCaveGenerator::addFeature(const CarveChunkGrid &grid, const Pos2D baseChunk, MU c_bool accurate) {
    if (grid.isEmpty()) return;

    int tunnelCount = m_rng.nextInt(40);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);
    tunnelCount = m_rng.nextInt(tunnelCount + 1);

    if EXPECT_TRUE(m_rng.nextInt(15) != 0) { return; }

    RecordedTunnel recorded;

    for (int currentTunnel = 0; currentTunnel < tunnelCount; ++currentTunnel) {
        DoublePos3D pos; // Z, Y, X order
        pos.z = static_cast<double>(baseChunk.z * 16 + m_rng.nextInt(16));
        c_int maxY = m_rng.nextInt(120) + 8;
        pos.y = static_cast<double>(m_rng.nextInt(maxY));
        pos.x = static_cast<double>(baseChunk.x * 16 + m_rng.nextInt(16));

        c_bool startIsOcean = isOceanAt(pos.x, pos.z);

        int segmentCount = 1;
        if (m_rng.nextInt(4) == 0) {
            c_i64 roomSeed = m_rng.nextLongI();
            c_float roomWidth = m_rng.nextFloat() * 6.0F + 1.0F;
            if (startIsOcean) {
                recorded.hasBranches = false;
                recordBranch(recorded.trunk, roomSeed, pos, roomWidth, 0.0F, 0.0F, -1, 0, 0.5,
                             false, nullptr, recorded.hasBranches);
                recorded.trunk.originOcean = 1;
                recorded.subtreeBounds = recorded.trunk.bounds;
                replayTunnel(grid, baseChunk, recorded);
            }
            segmentCount += m_rng.nextInt(4);
        }

        for (int currentSegment = 0; currentSegment < segmentCount; ++currentSegment) {
            float yaw = m_rng.nextFloat() * PI_FLOAT;
            yaw += yaw;
            float pitch = m_rng.nextFloat() - 0.5F;
            pitch = (pitch + pitch) * 0.125F;
            float width = m_rng.nextFloat();
            width += width;
            width = m_rng.nextFloat() + width;
            c_i64 seed = m_rng.nextLongI();

            // Non-ocean unsplit tunnels can never carve any block
            if (!startIsOcean && width <= 1.0F) continue;

            recorded.hasBranches = false;
            recordBranch(recorded.trunk, seed, pos, width, yaw, pitch, 0, 0, 1.0,
                         true, recorded.branches.data(), recorded.hasBranches);
            recorded.trunk.originOcean = startIsOcean ? 1 : 0;

            if (!startIsOcean) {
                if (!recorded.hasBranches) continue;
                // Both branches share the same split origin; if it's not oceanic, nothing can carve.
                c_bool branchIsOcean = isOceanAt(recorded.branches[0].origin.x, recorded.branches[0].origin.z);
                if (!branchIsOcean) continue;
                recorded.branches[0].originOcean = 1;
                recorded.branches[1].originOcean = 1;
            }

            recorded.subtreeBounds = recorded.trunk.bounds;
            if (recorded.hasBranches) {
                recorded.subtreeBounds.merge(recorded.branches[0].bounds);
                recorded.subtreeBounds.merge(recorded.branches[1].bounds);
            }
            replayTunnel(grid, baseChunk, recorded);
        }
    }
}


void WaterCaveGenerator::addFeature(World &worldIn, const Pos2D baseChunk, c_bool accurate) {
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
