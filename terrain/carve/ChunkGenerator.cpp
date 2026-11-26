#include "ChunkGenerator.hpp"

#include "terrain/biomes/biome.hpp"

#include "common/range.hpp"
#include "common/timer.hpp"
#include "terrain/biomes/biomeDepthAndScale.hpp"
#include "terrain/noise/NoiseGen.hpp"


/*
for (int i = -2; i <= 2; ++i) {
    for (int j = -2; j <= 2; ++j) {
        c_float f = 10.0F / sqrt(static_cast<float>(i * i + j * j) + 0.2F);
        biomeWeights[i + 2 + (j + 2) * 5] = f;
    }
}
 */

double timeNoiseSetup = 0;

static_assert(sizeof(float) == sizeof(uint32_t), "float and uint32_t must be the same size");
static constexpr std::array<uint32_t, 25> BIOME_WEIGHTS = {
        0x405F7F69, 0x408C544C, 0x409C24DE, 0x408C544C, 0x405F7F69,
        0x408C544C, 0x40D7BE74, 0x41120F31, 0x40D7BE74, 0x408C544C,
        0x409C24DE, 0x41120F31, 0x41B2E2AC, 0x41120F31, 0x409C24DE,
        0x408C544C, 0x40D7BE74, 0x41120F31, 0x40D7BE74, 0x408C544C,
        0x405F7F69, 0x408C544C, 0x409C24DE, 0x408C544C, 0x405F7F69,
};


ChunkGeneratorOverWorld::ChunkGeneratorOverWorld(const Generator& generator)
    : g(&generator), chunkNoise(g->getChunkNoise()), rng(g->getChunkNoise().rng), depthRegion(), depthBuffer(),
      heightMap(), mainNoiseRegion(), minLimitRegion(), maxLimitRegion() {

    // rng.setSeed(g->getWorldSeed());
    // Timer time;
    // minLimitPerlinNoise.setNoiseGeneratorOctaves(rng, 16);
    // maxLimitPerlinNoise.setNoiseGeneratorOctaves(rng, 16);
    // mainPerlinNoise.setNoiseGeneratorOctaves(rng, 8);
    // surfaceNoise.setNoiseGeneratorPerlin(rng, 4);
    // scaleNoise.setNoiseGeneratorOctaves(rng, 10);
    // depthNoise.setNoiseGeneratorOctaves(rng, 16);
    // timeNoiseSetup += time.getSeconds();

    // forestNoise.setNoiseGeneratorOctaves(&rng, 8);

    biomesForGeneration = nullptr;
}


ChunkGeneratorOverWorld::~ChunkGeneratorOverWorld() {
    if (biomesForGeneration) free(biomesForGeneration);
}


void ChunkGeneratorOverWorld::setBiomesForGeneration(c_int x, c_int z, c_int width, c_int height,
                                                     c_u32 scale) {
    Range r{};
    // if ((scale & 0b1000000010101) == scale ) { // faster comparison
    if (scale == 1 || scale == 4 || scale == 16 || scale == 64 || scale == 256) {
        r.scale = scale;
    } else {
        r.scale = 1;
    }
    // Define the position and size for a horizontal area:
    r.x = x; r.z = z;            // position (x,z)
    r.sx = width; r.sz = height; // size (width,height)
    // Set the vertical range as a plane near sea level at scale 1:4.
    // r.y = 1, r.sy = 1;

    biome_t* biomeIds = g->allocCache(r);
    g->genBiomes(biomeIds, r);
    if (biomesForGeneration) free(biomesForGeneration);
    biomesForGeneration = biomeIds;
}


void ChunkGeneratorOverWorld::setBlocksInChunk(c_int chunkX, c_int chunkZ, ChunkPrimer* primer) {

    generateHeightmap(chunkX * 4, 0, chunkZ * 4);
    c_bool chunkHasHeightFalloff = hasHeightFalloff(chunkX, chunkZ);

    for (int subX = 0; subX < 4; ++subX) {
        c_int j = subX * 5;
        c_int k = (subX + 1) * 5;

        for (int subZ = 0; subZ < 4; ++subZ) {
            c_int i1 = (j + subZ) * 17;
            c_int j1 = (j + subZ + 1) * 17;
            c_int k1 = (k + subZ) * 17;
            c_int l1 = (k + subZ + 1) * 17;

            for (int subY = 0; subY < 16; ++subY) {

                double h00 = heightMap[i1 + subY];
                double h10 = heightMap[j1 + subY];
                double h01 = heightMap[k1 + subY];
                double h11 = heightMap[l1 + subY];

                c_double iy00 = (heightMap[i1 + subY + 1] - h00) * 0.125;
                c_double iy10 = (heightMap[j1 + subY + 1] - h10) * 0.125;
                c_double iy01 = (heightMap[k1 + subY + 1] - h01) * 0.125;
                c_double iy11 = (heightMap[l1 + subY + 1] - h11) * 0.125;

                for (int ym = 0; ym < 8; ++ym) {
                    c_int y = subY * 8 + ym;

                    double heightAtXZ0 = h00;
                    double heightAtXZ1 = h10;

                    c_double xiZ0 = (h01 - h00) * 0.25;
                    c_double xzZ1 = (h11 - h10) * 0.25;

                    static constexpr int SEA_LEVEL = 64;

                    for (int xm = 0; xm < 4; ++xm) {
                        c_int x = subX * 4 + xm;

                        c_double hStep = (heightAtXZ1 - heightAtXZ0) * 0.25;
                        double density = heightAtXZ0 - hStep;
                        // int defaultId = (subY * 8 + ym < SEA_LEVEL) ? 9 : 0;

                        if (chunkHasHeightFalloff) {
                            // Slower path with height falloff
                            for (int zm = 0; zm < 4; ++zm) {
                                c_int z = subZ * 4 + zm;
                                c_int worldX = chunkX * 16 + x;
                                c_int worldZ = chunkZ * 16 + z;

                                c_double heightFalloff = getHeightFalloff(worldX, worldZ);

                                density += hStep;

                                u16 blockId;
                                if (static_cast<int>(heightFalloff) == 128) {
                                    blockId = (y <= SEA_LEVEL - 10) ? 1 : ((y < SEA_LEVEL) ? 9 : 0);
                                } else {
                                    blockId = (density > heightFalloff) ? 1 : ((y < SEA_LEVEL) ? 9 : 0);
                                }

                                if (blockId != 0) {
                                    primer->setBlockId(x, y, z, blockId);
                                }
                            }
                        } else {
                            // Fast path: no height falloff, no world coordinate calculation
                            for (int zm = 0; zm < 4; ++zm) {
                                c_int z = subZ * 4 + zm;

                                density += hStep;

                                c_u16 blockId = (density > 0.0) ? 1 : ((y < SEA_LEVEL) ? 9 : 0);

                                if (blockId != 0) {
                                    primer->setBlockId(x, y, z, blockId);
                                }
                            }
                        }

                        heightAtXZ0 += xiZ0;
                        heightAtXZ1 += xzZ1;
                    }

                    h00 += iy00;
                    h10 += iy10;
                    h01 += iy01;
                    h11 += iy11;
                }
            }
        }
    }

}


void ChunkGeneratorOverWorld::replaceBiomeBlocks(c_int chunkX, c_int chunkZ, ChunkPrimer* primer) {
    // ---------------------------------------------------------------------------------------------
    // beta 1.6.6 ChunkProviderGenerate.replaceBlocksForBiome, ported statement for statement.
    // The three noise fields are sampled at DIFFERENT offsets than one might expect (gravel at
    // y = 109.0134, stone at 1/16 instead of 1/32), and the whole column loop draws from the chunk
    // RNG four times per column in a fixed order, so the structure below matters for parity.
    // ---------------------------------------------------------------------------------------------
    c_int blockX = chunkX * 16;
    c_int blockZ = chunkZ * 16;
    constexpr double var6 = 1.0 / 32.0;

    // beta: sandNoise AND gravelNoise both come from field_909_n; stoneNoise from field_908_o.
    chunkNoise.sandNoise.getRegionD<double, 16, 16, 1, var6, var6, 1.0>(
            g, sandNoiseBuffer, blockX, blockZ, 0.0);
    chunkNoise.sandNoise.getRegionD<double, 16, 1, 16, var6, 1.0, var6>(
            g, gravelNoiseBuffer, blockX, 109.0134, blockZ);
    chunkNoise.stoneNoise.getRegionD<double, 16, 16, 1, var6 * 2.0, var6 * 2.0, var6 * 2.0>(
            g, stoneNoiseBuffer, blockX, blockZ, 0.0);

    constexpr int seaLevel = 64;

    static const bool dbgEnabled = getenv("BATCH_DEBUG") != nullptr;
    static int dbgChunks = 0;
    static double dbgSumStone = 0, dbgSumSand = 0;
    static long dbgCount = 0;
    const bool dbg = dbgEnabled && dbgChunks < 3;
    int dbgStone = 0, dbgNeg = 0;
    double dbgMinStone = 1e9, dbgMaxStone = -1e9, dbgMinSand = 1e9, dbgMaxSand = -1e9;

    for (int var8 = 0; var8 < 16; ++var8) {          // beta outer loop = z
        for (int var9 = 0; var9 < 16; ++var9) {      // beta inner loop = x
            const int idx = var8 + var9 * 16;
            const Biome *biome = Biome::getBiomeForId(biomesForGeneration[idx]);

            const bool sand = sandNoiseBuffer[idx] + rng.nextDouble() * 0.2 > 0.0;
            const bool gravel = gravelNoiseBuffer[idx] + rng.nextDouble() * 0.2 > 3.0;
            c_int stoneDepth = static_cast<int>(stoneNoiseBuffer[idx] / 3.0 + 3.0 + rng.nextDouble() * 0.25);
            if (dbg) {
                dbgMinStone = std::min(dbgMinStone, stoneNoiseBuffer[idx]);
                dbgMaxStone = std::max(dbgMaxStone, stoneNoiseBuffer[idx]);
                dbgMinSand = std::min(dbgMinSand, sandNoiseBuffer[idx]);
                dbgMaxSand = std::max(dbgMaxSand, sandNoiseBuffer[idx]);
                if (stoneDepth <= 0) ++dbgNeg;
                ++dbgStone;
            }

            int filler = -1;
            u16 topBlock = static_cast<u16>(biome->m_topBlock.getID());
            u16 fillerBlock = static_cast<u16>(biome->m_fillerBlock.getID());

            for (int y = 127; y >= 0; --y) {
                if (y <= 0 + rng.nextInt(5)) {
                    primer->setBlockId(var9, y, var8, lce::blocks::BEDROCK_ID);
                    continue;
                }

                const u16 existing = primer->getBlockId(var9, y, var8);
                if (existing == lce::blocks::AIR_ID) {
                    filler = -1;
                } else if (existing == lce::blocks::STONE_ID) {
                    if (filler == -1) {
                        if (stoneDepth <= 0) {
                            topBlock = lce::blocks::AIR_ID;
                            fillerBlock = lce::blocks::STONE_ID;
                        } else if (y >= seaLevel - 4 && y <= seaLevel + 1) {
                            topBlock = static_cast<u16>(biome->m_topBlock.getID());
                            fillerBlock = static_cast<u16>(biome->m_fillerBlock.getID());
                            if (gravel) { topBlock = lce::blocks::AIR_ID; fillerBlock = lce::blocks::GRAVEL_ID; }
                            if (sand)   { topBlock = lce::blocks::SAND_ID; fillerBlock = lce::blocks::SAND_ID; }
                        }

                        if (y < seaLevel && topBlock == lce::blocks::AIR_ID) {
                            topBlock = lce::blocks::STILL_WATER_ID;
                        }

                        filler = stoneDepth;
                        primer->setBlockId(var9, y, var8, (y >= seaLevel - 1) ? topBlock : fillerBlock);
                    } else if (filler > 0) {
                        --filler;
                        primer->setBlockId(var9, y, var8, fillerBlock);
                        if (filler == 0 && fillerBlock == lce::blocks::SAND_ID) {
                            filler = rng.nextInt(4);
                            fillerBlock = lce::blocks::SANDSTONE_ID;
                        }
                    }
                }
            }
        }
    }
    if (dbgEnabled) {
        double ms = 0, mn = 0;
        for (double v : stoneNoiseBuffer) ms += v;
        for (double v : sandNoiseBuffer) mn += v;
        dbgSumStone += ms / 256.0;
        dbgSumSand += mn / 256.0;
        if (dbgEnabled && ++dbgCount % 100 == 0) {
            fprintf(stderr, "  [noise-mean] chunks=%ld stone=%.3f sand=%.3f\n",
                    dbgCount, dbgSumStone / dbgCount, dbgSumSand / dbgCount);
        }
    }
    if (dbg) {
        int nGrass = 0, nDirt = 0, nStone = 0, nSand = 0, nAir = 0, nOther = 0;
        for (int lx = 0; lx < 16; ++lx) {
            for (int lz = 0; lz < 16; ++lz) {
                int top = 0;
                for (int y = 127; y >= 0; --y) {
                    const u16 b = primer->getBlockId(lx, y, lz);
                    if (b != 0) { top = (int) b; break; }
                }
                switch (top) {
                    case 2: ++nGrass; break;
                    case 3: ++nDirt; break;
                    case 1: ++nStone; break;
                    case 12: ++nSand; break;
                    case 0: ++nAir; break;
                    default: ++nOther; break;
                }
            }
        }
        fprintf(stderr, "  [top] grass=%d dirt=%d stone=%d sand=%d air=%d other=%d\n",
                nGrass, nDirt, nStone, nSand, nAir, nOther);
        const Biome *b0 = Biome::getBiomeForId(biomesForGeneration[0]);
        fprintf(stderr, "  [surface] chunk(%d,%d) stoneNoise[%.2f..%.2f] sandNoise[%.2f..%.2f] stoneDepth<=0 in %d/%d cols  biome0 id=%d top=%d filler=%d\n",
                chunkX, chunkZ, dbgMinStone, dbgMaxStone, dbgMinSand, dbgMaxSand, dbgNeg, dbgStone,
                (int) biomesForGeneration[0], (int) b0->m_topBlock.getID(), (int) b0->m_fillerBlock.getID());
        ++dbgChunks;
    }

}

void ChunkGeneratorOverWorld::provideChunk(ChunkPrimer *chunkPrimer, c_int x,c_int z) {
    rng.setSeed(static_cast<u64>(static_cast<i64>(x) * 341873128712LL + static_cast<i64>(z) * 132897987541LL));
    setBiomesForGeneration(x * 4 - 2, z * 4 - 2, 10, 10, 4);
    setBlocksInChunk(x, z, chunkPrimer);
    setBiomesForGeneration(x * 16, z * 16, 16, 16, 1);
    replaceBiomeBlocks(x, z, chunkPrimer);
    chunkPrimer->stage = Stage::STAGE_WATER_CAVES;
}


void ChunkGeneratorOverWorld::generateHeightmap(c_int x, c_int y, c_int z) {
    // ---------------------------------------------------------------------------------------------
    // beta samples the climate on the chunk's 16x16 grid and then reads it at
    //   ti = i * (16 / 5) + (16 / 5) / 2   ->  1, 4, 7, 10, 13
    // inside func_4061_a.  Sampling the noise directly on a 4-block grid from offset 0 (as this
    // function used to) is one block out AND uses a 4-block spacing, which moves the whole density
    // field: for seed 123456 at (-113,257) the validated filter puts the top solid block at y=57
    // while this generator had rock at y=69.
    // ---------------------------------------------------------------------------------------------
    std::array<double, 256> temp16{}, humid16{}, detail16{};
    chunkNoise.tempNoise.  getRegion<16, 16, 0.025 / 1.5, 0.025 / 1.5, 0.5, 0.25>(g->getConsole(), temp16,  x * 4, z * 4);
    chunkNoise.humidNoise. getRegion<16, 16, 0.05  / 1.5, 0.05  / 1.5, 0.5, 1.0 / 3.0>(g->getConsole(), humid16, x * 4, z * 4);
    chunkNoise.detailNoise.getRegion<16, 16, 0.25  / 1.5, 0.25  / 1.5, 0.5, 0.5882352941176471>(g->getConsole(), detail16, x * 4, z * 4);

    constexpr int step = 16 / 5;              // 3
    constexpr int half = step / 2;            // 1
    for (int i = 0; i < 5; ++i) {
        const int ti = i * step + half;
        for (int k = 0; k < 5; ++k) {
            const int tk = k * step + half;
            // the 2D perlin writes z-major: value(x, z) lives at z * 16 + x
            const int idx16 = tk * 16 + ti;
            const int out = i * 5 + k;

            const double detail_blend = detail16[idx16] * 1.1 + 0.5;

            double temp = (temp16[idx16] * 0.15 + 0.7) * 0.99 + detail_blend * 0.01;
            temp = 1.0 - (1.0 - temp) * (1.0 - temp);
            if (temp < 0.0) temp = 0.0;
            if (temp > 1.0) temp = 1.0;
            tempRegion[out] = temp;

            double humid = (humid16[idx16] * 0.15 + 0.5) * 0.998 + detail_blend * 0.002;
            if (humid < 0.0) humid = 0.0;
            if (humid > 1.0) humid = 1.0;
            humidRegion[out] = humid;
        }
    }

    chunkNoise.scaleNoise.         getRegion<double, 5,  1, 5, 1.121,   1.0,      1.121  >(g, scaleRegion,     x, 10, z);
    chunkNoise.depthNoise.         getRegion<double, 5,  1, 5, 200.0,   1.0,      200.0  >(g, depthRegion,     x, 10, z);
    chunkNoise.maxLimitPerlinNoise.getRegion<double, 5, 17, 5, 684.412, 684.412,  684.412>(g, maxLimitRegion,  x,  y, z);
    chunkNoise.minLimitPerlinNoise.getRegion<double, 5, 17, 5, 684.412, 684.412,  684.412>(g, minLimitRegion,  x,  y, z);
    chunkNoise.mainPerlinNoise.    getRegion<double, 5, 17, 5, 8.55515, 4.277575, 8.55515>(g, mainNoiseRegion, x,  y, z);
    size_t limitIdx = 0;
    int gridIdx = 0;
    constexpr int y_segments = 17;

    for (int cellX = 0; cellX < 5; ++cellX) {
        for (int cellZ = 0; cellZ < 5; ++cellZ) {
            double temp = tempRegion[gridIdx];
            double humid = humidRegion[gridIdx];

            double tempHumidFactor = humid * temp;
            double climateMultiplier = 1.0 - tempHumidFactor;
            climateMultiplier *= climateMultiplier;
            climateMultiplier *= climateMultiplier;
            climateMultiplier = 1.0 - climateMultiplier;

            // 2. Calculate Volatility (Terrain Roughness)
            double volatility = (scaleRegion[gridIdx] + 256.0) / 512.0;
            volatility *= climateMultiplier;
            if(volatility > 1.0) volatility = 1.0;

            // 3. Calculate Raw Base Height
            double rawBaseHeight = depthRegion[gridIdx] / 8000.0;

            // Replicate the exact Beta 1.6.6 shaping logic
            if(rawBaseHeight < 0.0) rawBaseHeight = -rawBaseHeight * 0.3;
            rawBaseHeight = rawBaseHeight * 3.0 - 2.0;

            if(rawBaseHeight < 0.0) {
                rawBaseHeight /= 2.0;
                if(rawBaseHeight < -1.0) rawBaseHeight = -1.0;
                rawBaseHeight /= 1.4;
                rawBaseHeight /= 2.0;
                volatility = 0.0;
            } else {
                if(rawBaseHeight > 1.0) rawBaseHeight = 1.0;
                rawBaseHeight /= 8.0;
            }

            if(volatility < 0.0) volatility = 0.0;
            volatility += 0.5;

            rawBaseHeight = rawBaseHeight * y_segments / 16.0;

            // Final Base Height for this X/Z column
            double baseHeight = y_segments / 2.0 + rawBaseHeight * 4.0;

            for(int y_segment = 0; y_segment < y_segments; ++y_segment) {
                double interpolatedNoise = 0.0;
                double heightFalloff = ((double)y_segment - baseHeight) * 12.0 / volatility;
                if(heightFalloff < 0.0) {
                    heightFalloff *= 4.0;
                }

                double maxLimit = maxLimitRegion[limitIdx] / 512.0;
                double minLimit = minLimitRegion[limitIdx] / 512.0;
                double mainNoiseBlend = (mainNoiseRegion[limitIdx] / 10.0 + 1.0) / 2.0;
                if(mainNoiseBlend < 0.0) {
                    interpolatedNoise = maxLimit;
                } else if(mainNoiseBlend > 1.0) {
                    interpolatedNoise = minLimit;
                } else {
                    interpolatedNoise = maxLimit + (minLimit - maxLimit) * mainNoiseBlend;
                }

                interpolatedNoise -= heightFalloff;
                if(y_segment > y_segments - 4) {
                    double topFade = (double)((float)(y_segment - (y_segments - 4)) / 3.0F);
                    interpolatedNoise = interpolatedNoise * (1.0 - topFade) + -10.0 * topFade;
                }

                heightMap[limitIdx] = interpolatedNoise;
                ++limitIdx;
            }


            ++gridIdx;
        }
    }
}

inline bool ChunkGeneratorOverWorld::hasHeightFalloff(c_int chunkX, c_int chunkZ) const {
    c_int b = g->getWorldChunkBounds(); // half-size (world in [-b, b-1])

    // Fast interior reject: strictly >31 from all 4 edges => falloff is 0.
    return b - std::abs(chunkX + (chunkX > 0)) < HEIGHT_FALLOFF_BORDER_CHUNKS ||
           b - std::abs(chunkZ + (chunkZ > 0)) < HEIGHT_FALLOFF_BORDER_CHUNKS;
}

inline double ChunkGeneratorOverWorld::getHeightFalloff(c_int blockX, c_int blockZ) const {
    // BORDER = 32; result = max(0, 32 - nearestDist) * 4

    const int b = g->getWorldCoordinateBounds(); // half-size (world in [-b, b-1])

    c_int distToMinX = std::max(0, blockX + b);
    c_int distToMaxX = std::max(0, b - blockX - 1);
    c_int distToMinZ = std::max(0, blockZ + b);
    c_int distToMaxZ = std::max(0, b - blockZ - 1);

    c_int nearestDist = std::min(std::min(distToMinX, distToMaxX),
                                 std::min(distToMinZ, distToMaxZ));

    c_int h = HEIGHT_FALLOFF_BORDER - nearestDist;
    if (h <= 0) return 0.0;
    return static_cast<double>(h << 2); // *4 via shift
}
