#include "ChunkGenerator.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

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
// 10.0F / sqrtf(float(i * i + j * j) + 0.2F) in IEEE-754 float32
static constexpr std::array<uint32_t, 25> BIOME_WEIGHTS = {
        0x405F7F69, 0x408C544C, 0x409C24DE, 0x408C544C, 0x405F7F69,
        0x408C544C, 0x40D7BE73, 0x41120F31, 0x40D7BE73, 0x408C544C,
        0x409C24DE, 0x41120F31, 0x41B2E2AC, 0x41120F31, 0x409C24DE,
        0x408C544C, 0x40D7BE73, 0x41120F31, 0x40D7BE73, 0x408C544C,
        0x405F7F69, 0x408C544C, 0x409C24DE, 0x408C544C, 0x405F7F69,
};

namespace {
    constexpr int MODERN_SEA_LEVEL = 63;
    constexpr int MODERN_TOP_Y = 127;

    enum ClayColor : u8 {
        CLAY_WHITE = 0, CLAY_ORANGE = 1, CLAY_YELLOW = 4, CLAY_SILVER = 8, CLAY_BROWN = 12, CLAY_RED = 14,
        CLAY_PLAIN = 0xFF
    };

    constexpr lce::BlockState makeBlock(c_int id, c_int data = 0) {
        return {static_cast<u16>(id), static_cast<u8>(data)};
    }

    constexpr lce::BlockState makeClay(c_u8 color) {
        if (color == CLAY_PLAIN) return {lce::blocks::HARDENED_CLAY_ID, 0};
        return {lce::blocks::STAINED_HARDENED_CLAY_ID, color};
    }

    struct BiomeHeightAndScale { float height, scale; };

    BiomeHeightAndScale getHeightAndScale(const biome_t biome) {
        // Bamboo jungle hills are as flat as bamboo jungle in LCE (PS4 1.95)
        const biome_t id = (biome == bamboo_jungle_hills) ? bamboo_jungle : biome;
        double height = 0.0, scale = 0.0;
        getBiomeDepthAndScale<true, true, false, false>(id, &height, &scale, nullptr, nullptr);
        return {static_cast<float>(height), static_cast<float>(scale)};
    }

    const NoiseGeneratorPerlin<3>& frozenOceanNoise() {
        static const NoiseGeneratorPerlin<3> noise(RNG(3456ULL));
        return noise;
    }
}


ChunkGeneratorOverWorld::ChunkGeneratorOverWorld(const Generator& generator, c_i64 previousSeed)
    : g(&generator), chunkNoise(g->getChunkNoise()), rng(g->getChunkNoise().rng), depthRegion(), depthBuffer(),
      heightMap(), mainNoiseRegion(), minLimitRegion(), maxLimitRegion(), m_previousSeed(previousSeed) {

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


template<int SeaLevel>
void ChunkGeneratorOverWorld::setBlocksInChunkImpl(c_int chunkX, c_int chunkZ, ChunkPrimer* primer) {
    static constexpr int YStride = 17;
    static constexpr int SubYCount = 16;
    c_bool chunkHasHeightFalloff = hasHeightFalloff(chunkX, chunkZ);

    for (int subX = 0; subX < 4; ++subX) {
        c_int j = subX * 5;
        c_int k = (subX + 1) * 5;

        for (int subZ = 0; subZ < 4; ++subZ) {
            c_int i1 = (j + subZ) * YStride;
            c_int j1 = (j + subZ + 1) * YStride;
            c_int k1 = (k + subZ) * YStride;
            c_int l1 = (k + subZ + 1) * YStride;

            for (int subY = 0; subY < SubYCount; ++subY) {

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

                    for (int xm = 0; xm < 4; ++xm) {
                        c_int x = subX * 4 + xm;

                        c_double hStep = (heightAtXZ1 - heightAtXZ0) * 0.25;
                        double density = heightAtXZ0 - hStep;

                        if (chunkHasHeightFalloff) {
                            // Slower path with height falloff
                            for (int zm = 0; zm < 4; ++zm) {
                                c_int z = subZ * 4 + zm;
                                c_int worldX = chunkX * 16 + x;
                                c_int worldZ = chunkZ * 16 + z;

                                c_double heightFalloff = getHeightFalloff(worldX, worldZ);

                                density += hStep;

                                bool isStone = density > heightFalloff;
                                if (static_cast<int>(heightFalloff) == 128 && y < SeaLevel) {
                                    isStone = (y <= SeaLevel - 10);
                                }
                                c_u16 blockId = isStone ? 1 : ((y < SeaLevel) ? 9 : 0);

                                if (blockId != 0) {
                                    primer->setBlockId(x, y, z, blockId);
                                }
                            }
                        } else {
                            // Fast path: no height falloff, no world coordinate calculation
                            for (int zm = 0; zm < 4; ++zm) {
                                c_int z = subZ * 4 + zm;

                                density += hStep;

                                c_u16 blockId = (density > 0.0) ? 1 : ((y < SeaLevel) ? 9 : 0);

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

void ChunkGeneratorOverWorld::setBlocksInChunk(c_int chunkX, c_int chunkZ, ChunkPrimer* primer) {
    if (g->isBeta()) {
        generateHeightmapBeta(chunkX * 4, 0, chunkZ * 4);
        setBlocksInChunkImpl<64>(chunkX, chunkZ, primer);
    } else {
        generateHeightmapModern(chunkX * 4, 0, chunkZ * 4);
        setBlocksInChunkImpl<MODERN_SEA_LEVEL>(chunkX, chunkZ, primer);
    }
}


void ChunkGeneratorOverWorld::replaceBiomeBlocks(c_int chunkX, c_int chunkZ, ChunkPrimer* primer) {
    if (g->isBeta()) {
        replaceBiomeBlocksBeta(chunkX, chunkZ, primer);
    } else {
        replaceBiomeBlocksModern(chunkX, chunkZ, primer);
    }
}

void ChunkGeneratorOverWorld::replaceBiomeBlocksBeta(c_int chunkX, c_int chunkZ, ChunkPrimer* primer) {
    // ---------------------------------------------------------------------------------------------
    // beta 1.6.6 ChunkProviderGenerate.replaceBlocksForBiome, ported statement for statement.
    // The three noise fields are sampled at DIFFERENT offsets than one might expect (gravel at
    // y = 109.0134, stone at 1/16 instead of 1/32), and the whole column loop draws from the chunk
    // RNG four times per column in a fixed order, so the structure below matters for parity.
    // ---------------------------------------------------------------------------------------------
    c_int blockX = chunkX * 16;
    c_int blockZ = chunkZ * 16;
    constexpr double var6 = 1.0 / 32.0;

    std::array<double, 256> sandNoiseBuffer{};
    std::array<double, 256> gravelNoiseBuffer{};
    std::array<double, 256> stoneNoiseBuffer{};

    // beta: sandNoise AND gravelNoise both come from field_909_n; stoneNoise from field_908_o.
    chunkNoise.sandNoise.getRegionD<double, 16, 16, 1, var6, var6, 1.0>(
            g, sandNoiseBuffer, blockX, blockZ, 0.0);
    chunkNoise.sandNoise.getRegionD<double, 16, 1, 16, var6, 1.0, var6>(
            g, gravelNoiseBuffer, blockX, 109.0134, blockZ);
    chunkNoise.stoneNoise.getRegionD<double, 16, 16, 1, var6 * 2.0, var6 * 2.0, var6 * 2.0>(
            g, stoneNoiseBuffer, blockX, blockZ, 0.0);

    constexpr int seaLevel = 64;

    for (int var8 = 0; var8 < 16; ++var8) {          // beta outer loop = z
        for (int var9 = 0; var9 < 16; ++var9) {      // beta inner loop = x
            const int idx = var8 + var9 * 16;
            const Biome *biome = Biome::getBiomeForId(biomesForGeneration[idx]);

            const bool sand = sandNoiseBuffer[idx] + rng.nextDouble() * 0.2 > 0.0;
            const bool gravel = gravelNoiseBuffer[idx] + rng.nextDouble() * 0.2 > 3.0;
            c_int stoneDepth = static_cast<int>(stoneNoiseBuffer[idx] / 3.0 + 3.0 + rng.nextDouble() * 0.25);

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
}

void ChunkGeneratorOverWorld::provideChunk(ChunkPrimer *chunkPrimer, c_int x, c_int z) {
    rng.setSeed(static_cast<u64>(static_cast<i64>(x) * 341873128712LL + static_cast<i64>(z) * 132897987541LL));
    if (!g->isBeta()) {
        setBiomesForGeneration(x * 4 - 2, z * 4 - 2, 10, 10, 4);
    }
    setBlocksInChunk(x, z, chunkPrimer);
    setBiomesForGeneration(x * 16, z * 16, 16, 16, 1);
    replaceBiomeBlocks(x, z, chunkPrimer);
    chunkPrimer->stage = Stage::STAGE_WATER_CAVES;
}


void ChunkGeneratorOverWorld::generateHeightmap(c_int x, c_int y, c_int z) {
    if (g->isBeta()) {
        generateHeightmapBeta(x, y, z);
    } else {
        generateHeightmapModern(x, y, z);
    }
}

void ChunkGeneratorOverWorld::generateHeightmapModern(c_int x, c_int y, c_int z) {
    static constexpr int YCells = 17;
    static constexpr int TopFadeY = 13;
    static constexpr double SCALE = static_cast<double>(684.412F);
    static constexpr double MAIN_SCALE_XZ = static_cast<double>(684.412F / 80.0F);
    static constexpr double MAIN_SCALE_Y = static_cast<double>(684.412F / 160.0F);

    chunkNoise.depthNoise.getRegion<double, 5, 1, 5, 200.0, 1.0, 200.0>(g, depthRegion, x, 10, z);
    chunkNoise.mainPerlinNoise.getRegion<double, 5, 17, 5, MAIN_SCALE_XZ, MAIN_SCALE_Y, MAIN_SCALE_XZ>(g, mainNoiseRegion, x, y, z);
    chunkNoise.minLimitPerlinNoise.getRegion<double, 5, 17, 5, SCALE, SCALE, SCALE>(g, minLimitRegion, x, y, z);
    chunkNoise.maxLimitPerlinNoise.getRegion<double, 5, 17, 5, SCALE, SCALE, SCALE>(g, maxLimitRegion, x, y, z);

    std::array<BiomeHeightAndScale, 100> shapes{};
    for (size_t i = 0; i < shapes.size(); ++i) {
        shapes[i] = getHeightAndScale(biomesForGeneration[i]);
    }

    size_t noiseIdx = 0;
    size_t depthIdx = 0;

    for (int cellX = 0; cellX < 5; ++cellX) {
        for (int cellZ = 0; cellZ < 5; ++cellZ) {
            float scaleAvg = 0.0F;
            float depthAvg = 0.0F;
            float weightSum = 0.0F;
            c_float centerHeight = shapes[static_cast<size_t>(cellX + 2 + (cellZ + 2) * 10)].height;

            for (int dx = 0; dx < 5; ++dx) {
                for (int dz = 0; dz < 5; ++dz) {
                    const BiomeHeightAndScale& near = shapes[static_cast<size_t>(cellX + dx + (cellZ + dz) * 10)];
                    float w = std::bit_cast<float>(BIOME_WEIGHTS[static_cast<size_t>(dx + dz * 5)]) / (near.height + 2.0F);
                    if (near.height > centerHeight) w /= 2.0F;
                    scaleAvg += near.scale * w;
                    depthAvg += near.height * w;
                    weightSum += w;
                }
            }

            scaleAvg = scaleAvg / weightSum;
            depthAvg = depthAvg / weightSum;
            scaleAvg = scaleAvg * 0.9F + 0.1F;
            depthAvg = (depthAvg * 4.0F - 1.0F) / 8.0F;
            double depthNoiseOffset = depthRegion[depthIdx] / 8000.0;

            if (depthNoiseOffset < 0.0) {
                depthNoiseOffset = -depthNoiseOffset * 0.3;
            }
            depthNoiseOffset = depthNoiseOffset * 3.0 - 2.0;

            if (depthNoiseOffset < 0.0) {
                depthNoiseOffset = depthNoiseOffset / 2.0;
                if (depthNoiseOffset < -1.0)
                    depthNoiseOffset = -1.0;
                depthNoiseOffset = depthNoiseOffset / 1.4;
                depthNoiseOffset = depthNoiseOffset / 2.0;
            } else {
                if (depthNoiseOffset > 1.0)
                    depthNoiseOffset = 1.0;
                depthNoiseOffset = depthNoiseOffset / 8.0;
            }

            ++depthIdx;
            auto depthBlend = static_cast<double>(depthAvg);
            c_auto scaleAvgD = static_cast<double>(scaleAvg);
            depthBlend = depthBlend + depthNoiseOffset * 0.2;
            depthBlend = depthBlend * 8.5 / 8.0; // baseSize = 8.5
            c_double heightCenter = 8.5 + depthBlend * 4.0;

            for (int yIdx = 0; yIdx < YCells; ++yIdx) {
                double densityFalloff = (static_cast<double>(yIdx) - heightCenter) * 12.0 * 128.0 / 256.0 / scaleAvgD;

                if (densityFalloff < 0.0) densityFalloff *= 4.0;

                c_double minNoise = minLimitRegion[noiseIdx] / 512.0; // lowerLimitScale = 512.0
                c_double maxNoise = maxLimitRegion[noiseIdx] / 512.0; // upperLimitScale = 512.0
                c_double mainBlend = (mainNoiseRegion[noiseIdx] / 10.0 + 1.0) / 2.0;
                double density = MathHelper::clampedLerp(mainBlend, minNoise, maxNoise) - densityFalloff;

                if (yIdx > TopFadeY) {
                    c_auto topFade = static_cast<double>(static_cast<float>(yIdx - TopFadeY) / 3.0F);
                    density = density * (1.0 - topFade) + -10.0 * topFade;
                }

                heightMap[noiseIdx] = density;
                ++noiseIdx;
            }
        }
    }
}

void ChunkGeneratorOverWorld::generateHeightmapBeta(c_int x, c_int y, c_int z) {
    // ---------------------------------------------------------------------------------------------
    // beta 1.6.6 samples the climate on the chunk's 16x16 grid and then reads it at
    //   ti = i * (16 / 5) + (16 / 5) / 2   ->  1, 4, 7, 10, 13
    // inside func_4061_a.
    // ---------------------------------------------------------------------------------------------
    std::array<double, 256> temp16{}, humid16{}, detail16{};
    chunkNoise.tempNoise.  getRegionBeta<16, 16, 0.025 / 1.5, 0.025 / 1.5, 0.5, 0.25>(temp16,  x * 4, z * 4);
    chunkNoise.humidNoise. getRegionBeta<16, 16, 0.05  / 1.5, 0.05  / 1.5, 0.5, 1.0 / 3.0>(humid16, x * 4, z * 4);
    chunkNoise.detailNoise.getRegionBeta<16, 16, 0.25  / 1.5, 0.25  / 1.5, 0.5, 0.5882352941176471>(detail16, x * 4, z * 4);

    std::array<double, 25> tempRegion{};
    std::array<double, 25> humidRegion{};
    std::array<double, 25> scaleRegion{};
    std::array<double, 425> betaMainNoiseRegion{};
    std::array<double, 425> betaMinLimitRegion{};
    std::array<double, 425> betaMaxLimitRegion{};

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

    chunkNoise.scaleNoise.         getRegion<double, 5,  1, 5, 1.121,   1.0,      1.121  >(g, scaleRegion,         x, 10, z);
    chunkNoise.depthNoise.         getRegion<double, 5,  1, 5, 200.0,   1.0,      200.0  >(g, depthRegion,         x, 10, z);
    chunkNoise.maxLimitPerlinNoise.getRegion<double, 5, 17, 5, 684.412, 684.412,  684.412>(g, betaMaxLimitRegion,  x,  y, z);
    chunkNoise.minLimitPerlinNoise.getRegion<double, 5, 17, 5, 684.412, 684.412,  684.412>(g, betaMinLimitRegion,  x,  y, z);
    chunkNoise.mainPerlinNoise.    getRegion<double, 5, 17, 5, 8.55515, 4.277575, 8.55515>(g, betaMainNoiseRegion, x,  y, z);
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
            if (volatility > 1.0) volatility = 1.0;

            // 3. Calculate Raw Base Height
            double rawBaseHeight = depthRegion[gridIdx] / 8000.0;

            // Replicate the exact Beta 1.6.6 shaping logic
            if (rawBaseHeight < 0.0) rawBaseHeight = -rawBaseHeight * 0.3;
            rawBaseHeight = rawBaseHeight * 3.0 - 2.0;

            if (rawBaseHeight < 0.0) {
                rawBaseHeight /= 2.0;
                if (rawBaseHeight < -1.0) rawBaseHeight = -1.0;
                rawBaseHeight /= 1.4;
                rawBaseHeight /= 2.0;
                volatility = 0.0;
            } else {
                if (rawBaseHeight > 1.0) rawBaseHeight = 1.0;
                rawBaseHeight /= 8.0;
            }

            if (volatility < 0.0) volatility = 0.0;
            volatility += 0.5;

            rawBaseHeight = rawBaseHeight * y_segments / 16.0;

            // Final Base Height for this X/Z column
            double baseHeight = y_segments / 2.0 + rawBaseHeight * 4.0;

            for (int y_segment = 0; y_segment < y_segments; ++y_segment) {
                double interpolatedNoise = 0.0;
                double heightFalloff = (static_cast<double>(y_segment) - baseHeight) * 12.0 / volatility;
                if (heightFalloff < 0.0) {
                    heightFalloff *= 4.0;
                }

                double maxLimit = betaMaxLimitRegion[limitIdx] / 512.0;
                double minLimit = betaMinLimitRegion[limitIdx] / 512.0;
                double mainNoiseBlend = (betaMainNoiseRegion[limitIdx] / 10.0 + 1.0) / 2.0;
                if (mainNoiseBlend < 0.0) {
                    interpolatedNoise = maxLimit;
                } else if (mainNoiseBlend > 1.0) {
                    interpolatedNoise = minLimit;
                } else {
                    interpolatedNoise = maxLimit + (minLimit - maxLimit) * mainNoiseBlend;
                }

                interpolatedNoise -= heightFalloff;
                if (y_segment > y_segments - 4) {
                    double topFade = static_cast<double>(static_cast<float>(y_segment - (y_segments - 4)) / 3.0F);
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


// =========================================================================
//  Modern LCE Surface, Icebergs, and Badlands (Elytra / Aquatic / Pillage)
// =========================================================================

const ChunkGeneratorOverWorld::PreviousSeedNoise& ChunkGeneratorOverWorld::getPreviousSeedNoise() {
    auto initFromSeed = [](c_i64 seed) {
        PreviousSeedNoise out{};
        RNG prevRng;
        prevRng.setSeed(static_cast<u64>(seed));
        out.main.setNoiseGeneratorPerlin(prevRng);
        out.roof.setNoiseGeneratorPerlin(prevRng);
        return out;
    };
    if (m_previousSeed == 0) {
        static const PreviousSeedNoise kDefaultPrevNoise = initFromSeed(0);
        return kDefaultPrevNoise;
    }
    if (!m_customPrevNoise.has_value()) {
        m_customPrevNoise.emplace(initFromSeed(m_previousSeed));
    }
    return *m_customPrevNoise;
}

void ChunkGeneratorOverWorld::ensureClayBands() {
    if (m_clayBands.initialized) return;
    m_clayBands.initialized = true;

    RNG bandRng;
    bandRng.setSeed(static_cast<u64>(g->getWorldSeed()));
    m_clayBands.colors.fill(CLAY_PLAIN);
    m_clayBands.offset.setNoiseGeneratorPerlin(bandRng);

    for (int y = 0; y < 64; ++y) {
        y += bandRng.nextInt(5) + 1;
        if (y < 64) m_clayBands.colors[static_cast<size_t>(y)] = CLAY_ORANGE;
    }

    auto addBands = [&](c_u8 color, c_int minHeight) {
        c_int count = bandRng.nextInt(4) + 2;
        for (int i = 0; i < count; ++i) {
            c_int height = bandRng.nextInt(3) + minHeight;
            c_int start = bandRng.nextInt(64);
            for (int y = start; y < 64 && y < start + height; ++y) {
                m_clayBands.colors[static_cast<size_t>(y)] = color;
            }
        }
    };
    addBands(CLAY_YELLOW, 1);
    addBands(CLAY_BROWN, 2);
    addBands(CLAY_RED, 1);

    c_int count = bandRng.nextInt(3) + 3;
    int y = 0;
    for (int i = 0; i < count; ++i) {
        y += bandRng.nextInt(16) + 4;
        if (y >= 64) continue;
        m_clayBands.colors[static_cast<size_t>(y)] = CLAY_WHITE;
        if (y > 1 && bandRng.nextBoolean()) m_clayBands.colors[static_cast<size_t>(y - 1)] = CLAY_SILVER;
        if (y < 63 && bandRng.nextBoolean()) m_clayBands.colors[static_cast<size_t>(y + 1)] = CLAY_SILVER;
    }
}

void ChunkGeneratorOverWorld::replaceBiomeBlocksModern(c_int chunkX, c_int chunkZ, ChunkPrimer* primer) {
    c_int startX = chunkX * 16;
    c_int startZ = chunkZ * 16;
    chunkNoise.surfaceNoise.getRegion<16, 16, 0.0625, 0.0625, 0.5, 1.0>(g->getConsole(), depthBuffer, startX, startZ);

    for (int i = 0; i < 16; ++i) {
        for (int j = 0; j < 16; ++j) {
            const size_t idx = static_cast<size_t>(j + i * 16);
            const biome_t biome = biomesForGeneration[idx];
            c_double noise = depthBuffer[idx];
            c_int blockX = startX + i;
            c_int blockZ = startZ + j;

            switch (biome) {
                case mesa:
                case mesa_plateau_stone:
                case mesa_plateau:
                case mesa_bryce:
                case mesa_plateau_stone_mutated:
                case mesa_plateau_mutated:
                    buildBadlands(primer, biome, blockX, blockZ, noise);
                    continue;
                case frozen_ocean:
                case deep_frozen_ocean:
                    buildIceberg(primer, blockX, blockZ, noise);
                    break;
                case swampland:
                case swampland_mutated:
                    buildSwampWater(primer, j, i, blockX, blockZ);
                    break;
                default:
                    break;
            }
            buildSurfaceColumn(primer, j, i, getSurfaceSpec(biome, blockX, blockZ, noise), noise);
        }
    }
}

ChunkGeneratorOverWorld::SurfaceSpec ChunkGeneratorOverWorld::getSurfaceSpec(
        const biome_t biome, c_int blockX, c_int blockZ, c_double noise) const {
    using namespace lce::blocks;
    SurfaceSpec s{makeBlock(GRASS_ID), makeBlock(DIRT_ID), makeBlock(GRAVEL_ID), 8, 0.5F};
    if (const Biome* b = Biome::getBiomeForId(biome); b != nullptr) {
        s.top = b->m_topBlock;
        s.filler = b->m_fillerBlock;
        s.temperature = b->m_temperature;
    }

    switch (biome) {
        case warm_ocean:
        case deep_warm_ocean:
        case lukewarm_ocean:
            s.seaFloor = makeBlock(SAND_ID);
            s.seaFloorDepth = 4;
            break;
        case deep_lukewarm_ocean:
            s.seaFloor = makeBlock(SAND_ID);
            break;
        case frozen_ocean:
        case deep_frozen_ocean:
            s.temperature = getFrozenOceanTemperature(blockX, blockZ);
            break;
        case extreme_hills_mutated:
        case extreme_hills_plus_trees_mutated:
            s.top = makeBlock(GRASS_ID);
            s.filler = makeBlock(DIRT_ID);
            if (noise < -1.0 || noise > 2.0) s.top = s.filler = makeBlock(GRAVEL_ID);
            else if (noise > 1.0) s.top = s.filler = makeBlock(STONE_ID);
            break;
        case extreme_hills:
            s.top = makeBlock(GRASS_ID);
            s.filler = makeBlock(DIRT_ID);
            if (noise > 1.0) s.top = s.filler = makeBlock(STONE_ID);
            break;
        case extreme_hills_edge:
        case extreme_hills_plus_trees:
            s.top = makeBlock(GRASS_ID);
            s.filler = makeBlock(DIRT_ID);
            break;
        case mega_taiga:
        case mega_taiga_hills:
        case mega_spruce_taiga:
        case redwood_taiga_hills_mutated:
            s.top = makeBlock(GRASS_ID);
            s.filler = makeBlock(DIRT_ID);
            if (noise > 1.75) s.top = makeBlock(DIRT_ID, 1);       // coarse dirt
            else if (noise > -0.95) s.top = makeBlock(DIRT_ID, 2); // podzol
            break;
        case savanna_mutated:
        case shattered_savanna_plateau:
            s.top = makeBlock(GRASS_ID);
            s.filler = makeBlock(DIRT_ID);
            if (noise > 1.75) s.top = s.filler = makeBlock(STONE_ID);
            else if (noise > -0.5) s.top = makeBlock(DIRT_ID, 1);
            break;
        default:
            break;
    }
    return s;
}

void ChunkGeneratorOverWorld::buildSurfaceColumn(ChunkPrimer* primer, c_int x, c_int z,
                                                 const SurfaceSpec& surface, c_double noise) {
    using namespace lce::blocks;
    lce::BlockState top = surface.top;
    lce::BlockState filler = surface.filler;
    c_int depth = static_cast<int>(noise / 3.0 + 3.0 + rng.nextDouble() * 0.25);
    int left = -1;

    for (int y = MODERN_TOP_Y; y >= 0; --y) {
        if (rng.nextInt(2) + 1 >= y) {
            primer->setBlockId(x, y, z, BEDROCK_ID);
            continue;
        }
        c_int id = primer->getBlockId(x, y, z);
        if (id == AIR_ID) {
            left = -1;
            continue;
        }
        if (id != STONE_ID) continue;

        if (left == -1) {
            if (depth < 1) {
                top = makeBlock(AIR_ID);
                filler = makeBlock(STONE_ID);
            } else if (y >= MODERN_SEA_LEVEL - 4 && y <= MODERN_SEA_LEVEL + 1) {
                top = surface.top;
                filler = surface.filler;
            }
            left = depth;
            if (y < MODERN_SEA_LEVEL && top.getID() == AIR_ID) {
                top = makeBlock(surface.temperature < 0.15F ? ICE_ID : STILL_WATER_ID);
            }
            if (y >= MODERN_SEA_LEVEL - 1) {
                primer->setBlock(x, y, z, top);
            } else if (y < MODERN_SEA_LEVEL - surface.seaFloorDepth) {
                top = makeBlock(AIR_ID);
                filler = makeBlock(STONE_ID);
                primer->setBlock(x, y, z, surface.seaFloor);
            } else {
                primer->setBlock(x, y, z, filler);
            }
        } else if (left > 0) {
            primer->setBlock(x, y, z, filler);
            if (--left == 0 && depth > 1 && filler.getID() == SAND_ID) {
                left = rng.nextInt(4) + std::max(0, y - MODERN_SEA_LEVEL);
                filler = makeBlock(filler.getDataTag() == 1 ? RED_SANDSTONE_ID : SANDSTONE_ID);
            }
        }
    }
}

void ChunkGeneratorOverWorld::buildSwampWater(ChunkPrimer* primer, c_int x, c_int z,
                                              c_int blockX, c_int blockZ) {
    using namespace lce::blocks;
    c_double noise = Biome::INFO_NOISE.getValue(blockX * 0.25, blockZ * 0.25);
    if (noise <= 0.0) return;

    for (int y = MODERN_TOP_Y; y >= 0; --y) {
        c_int id = primer->getBlockId(x, y, z);
        if (id == AIR_ID) continue;
        if (y == MODERN_SEA_LEVEL - 1 && id != STILL_WATER_ID) {
            primer->setBlockId(x, y, z, STILL_WATER_ID);
            if (noise < 0.12) primer->setBlockId(x, y + 1, z, LILY_PAD_ID);
        }
        break;
    }
}

float ChunkGeneratorOverWorld::getFrozenOceanTemperature(c_int blockX, c_int blockZ) {
    c_float noise = static_cast<float>(frozenOceanNoise().getValue(blockX * 0.05, blockZ * 0.05)) +
                    static_cast<float>(Biome::INFO_NOISE.getValue(blockX * 0.2, blockZ * 0.2));
    if (noise >= 0.3F) return 0.0F;
    return static_cast<float>(Biome::INFO_NOISE.getValue(blockX * 0.09, blockZ * 0.09)) < 0.8F ? 0.2F : 0.0F;
}

void ChunkGeneratorOverWorld::buildIceberg(ChunkPrimer* primer, c_int blockX, c_int blockZ, c_double noise) {
    using namespace lce::blocks;
    const PreviousSeedNoise& prevNoise = getPreviousSeedNoise();
    c_int x = blockX & 15; // not swapped here
    c_int z = blockZ & 15;
    c_auto size = static_cast<float>(std::min(std::fabs(noise), prevNoise.main.getValue(blockX * 0.1, blockZ * 0.1)));

    int top = 0;
    int bottom = MODERN_TOP_Y + 1; // no ice under water
    if (size > 1.8F) {
        c_auto roof = static_cast<float>(prevNoise.roof.getValue(0.9765625 * blockX, 0.9765625 * blockZ));
        float height = std::min(size * size * 0.8F, std::ceil(std::fabs(roof) * 40.0F) + 14.0F);
        if (getFrozenOceanTemperature(blockX, blockZ) > 0.1F) height -= 2.0F;
        top = static_cast<int>(height + 64.0F);
        c_float low = 64.0F - height - 7.0F;
        if (low != 0.0F) bottom = static_cast<int>(low);
    }

    c_int maxSnow = rng.nextInt(4) + 2;
    c_int snowLine = MODERN_SEA_LEVEL + 18 + rng.nextInt(10);
    int snow = 0;
    for (int y = MODERN_TOP_Y; y >= 0; --y) {
        if (rng.nextInt(2) + 1 >= y) {
            primer->setBlockId(x, y, z, BEDROCK_ID);
            continue;
        }
        c_int id = primer->getBlockId(x, y, z);
        bool isIce = false;
        if (id == AIR_ID) {
            isIce = y < top && rng.nextFloat() > 0.01F;
        } else if (id == STILL_WATER_ID) {
            isIce = y > bottom && y < MODERN_SEA_LEVEL && rng.nextFloat() > 0.15F;
        }
        if (!isIce) continue;

        if (y > snowLine && snow <= maxSnow) {
            primer->setBlockId(x, y, z, SNOW_BLOCK_ID);
            ++snow;
        } else {
            primer->setBlockId(x, y, z, PACKED_ICE_ID);
        }
    }
}

void ChunkGeneratorOverWorld::buildBadlands(ChunkPrimer* primer, const biome_t biome,
                                            c_int blockX, c_int blockZ, c_double noise) {
    using namespace lce::blocks;
    ensureClayBands();

    c_int x = blockZ & 15;
    c_int z = blockX & 15;
    c_bool hasPillars = (biome == mesa_bryce);
    c_bool hasGrass = (biome == mesa_plateau_stone || biome == mesa_plateau_stone_mutated);

    int pillarTop = 0;
    if (hasPillars) {
        const PreviousSeedNoise& prevNoise = getPreviousSeedNoise();
        c_double noiseX = (blockX & ~15) + (blockZ & 15);
        c_double noiseZ = (blockZ & ~15) + (blockX & 15);
        c_double size = std::min(std::fabs(noise), prevNoise.main.getValue(noiseX * 0.25, noiseZ * 0.25));
        if (size > 0.0) {
            c_double roof = prevNoise.roof.getValue(noiseX * 0.001953125, noiseZ * 0.001953125);
            pillarTop = static_cast<int>(std::min(size * size * 2.5, std::ceil(std::fabs(roof) * 50.0) + 14.0) + 64.0);
        }
    }

    c_double bandNoise = blockX * 0.001953125;
    c_int offset = static_cast<int>(std::floor(m_clayBands.offset.getValue(bandNoise, bandNoise) * 2.0 + 0.5));
    auto getBand = [&](c_int y) { return makeClay(m_clayBands.colors[static_cast<size_t>((offset + y + 64) % 64)]); };

    c_double thirdNoise = noise / 3.0;
    c_int depth = static_cast<int>(rng.nextDouble() * 0.25 + (thirdNoise + 3.0));
    c_bool isPlain = std::cos(thirdNoise * 3.141592653589793) > 0.0;
    bool isStone = false;
    bool isUnderSand = false;
    int left = -1;
    int placed = 0;

    for (int y = MODERN_TOP_Y; y >= 0; --y) {
        if (y < pillarTop && primer->getBlockId(x, y, z) == AIR_ID) primer->setBlockId(x, y, z, STONE_ID);
        if (rng.nextInt(2) + 1 >= y) {
            primer->setBlockId(x, y, z, BEDROCK_ID);
            continue;
        }
        if (placed > 14 && !hasPillars) continue;
        c_int id = primer->getBlockId(x, y, z);
        if (id == AIR_ID) {
            left = -1;
            continue;
        }
        if (id != STONE_ID) continue;

        if (left == -1) {
            if (depth < 1) isStone = true;
            else if (y >= MODERN_SEA_LEVEL - 4 && y <= MODERN_SEA_LEVEL + 1) isStone = false;
            left = depth + std::max(0, y - MODERN_SEA_LEVEL);

            isUnderSand = false;
            if (y < MODERN_SEA_LEVEL - 1) {
                primer->setBlock(x, y, z, isStone ? makeBlock(STONE_ID) : makeClay(CLAY_ORANGE));
            } else if (hasGrass && y > 86 + depth * 2) {
                primer->setBlock(x, y, z, isPlain ? makeBlock(DIRT_ID, 1) : makeBlock(GRASS_ID));
            } else if (y > MODERN_SEA_LEVEL + 3 + depth) {
                if (y < MODERN_SEA_LEVEL + 1) primer->setBlock(x, y, z, makeClay(CLAY_ORANGE));
                else primer->setBlock(x, y, z, isPlain ? makeBlock(HARDENED_CLAY_ID) : getBand(y));
            } else {
                primer->setBlock(x, y, z, makeBlock(SAND_ID, 1));
                isUnderSand = true;
            }
        } else if (left > 0) {
            --left;
            primer->setBlock(x, y, z, isUnderSand ? makeClay(CLAY_ORANGE) : getBand(y));
        }
        ++placed;
    }
}
