#include "PillageTerrain.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>

#include "common/MathHelper.hpp"
#include "common/constants.hpp"
#include "common/range.hpp"
#include "lce/blocks/__include.hpp"
#include "terrain/biomes/biome.hpp"
#include "terrain/biomes/biomeDepthAndScale.hpp"
#include "terrain/generator.hpp"

using namespace lce::blocks;

namespace {
    // 10 / sqrt(x * x + z * z + 0.2), with the last digits of this version
    constexpr std::array<uint32_t, 25> BIOME_WEIGHTS = {
            0x405F7F69, 0x408C544C, 0x409C24DE, 0x408C544C, 0x405F7F69,
            0x408C544C, 0x40D7BE73, 0x41120F31, 0x40D7BE73, 0x408C544C,
            0x409C24DE, 0x41120F31, 0x41B2E2AC, 0x41120F31, 0x409C24DE,
            0x408C544C, 0x40D7BE73, 0x41120F31, 0x40D7BE73, 0x408C544C,
            0x405F7F69, 0x408C544C, 0x409C24DE, 0x408C544C, 0x405F7F69,
    };

    enum ClayColor : u8 { WHITE = 0, ORANGE = 1, YELLOW = 4, SILVER = 8, BROWN = 12, RED = 14 };

    lce::BlockState clay(c_int color) { return {STAINED_HARDENED_CLAY_ID, static_cast<u8>(color)}; }
    lce::BlockState block(c_int id, c_int data = 0) { return {static_cast<u16>(id), static_cast<u8>(data)}; }

    /// Noise that is the same in every world
    template<int Levels>
    NoiseGeneratorPerlin<Levels> fixedNoise(c_u64 seed) {
        RNG rng;
        rng.setSeed(seed);
        return NoiseGeneratorPerlin<Levels>(rng);
    }

    const NoiseGeneratorPerlin<1>& patchNoise() {
        static const auto noise = fixedNoise<1>(2345);
        return noise;
    }

    const NoiseGeneratorPerlin<3>& frozenOceanNoise() {
        static const auto noise = fixedNoise<3>(3456);
        return noise;
    }

    struct HeightAndScale { float height, scale; };

    HeightAndScale getHeightAndScale(const biome_t biome) {
        // bamboo jungle hills are not higher than bamboo jungle in this version
        const biome_t id = biome == bamboo_jungle_hills ? bamboo_jungle : biome;
        if (id == shattered_savanna_plateau) return {1.05F, 1.2125F};
        double height, scale;
        getBiomeDepthAndScale<true, true, false, false>(id, &height, &scale, nullptr, nullptr);
        return {static_cast<float>(height), static_cast<float>(scale)};
    }

    std::vector<biome_t> getBiomes(const Generator& g, c_int scale, c_int x, c_int z, c_int size) {
        Range r{};
        r.scale = scale;
        r.x = x;
        r.z = z;
        r.sx = size;
        r.sz = size;
        biome_t* ids = g.allocCache(r);
        g.genBiomes(ids, r);
        std::vector<biome_t> biomes(ids, ids + size * size);
        free(ids);
        return biomes;
    }
}


PillageTerrain::PillageTerrain(const Generator& g, c_i64 previousSeed) : m_g(&g) {
    RNG rng;
    rng.setSeed(static_cast<u64>(previousSeed));
    m_icebergNoise.setNoiseGeneratorPerlin(rng);
    m_icebergRoofNoise.setNoiseGeneratorPerlin(rng);
    m_pillarNoise = m_icebergNoise;
    m_pillarRoofNoise = m_icebergRoofNoise;
    setBands();
}


void PillageTerrain::provideChunk(ChunkPrimer* chunk, const Pos2D chunkPos) {
    m_chunk = chunk;
    m_chunkPos = chunkPos;
    calculateDensity();
    placeLand();
    placeSurface();
}


#pragma region Land

void PillageTerrain::calculateDensity() {
    c_int cellX = m_chunkPos.x * 4;
    c_int cellZ = m_chunkPos.z * 4;

    // the scales are 32-bit numbers in the game
    static constexpr double SCALE = static_cast<double>(684.412F);
    static constexpr double MAIN_SCALE_XZ = static_cast<double>(684.412F / 80.0F);
    static constexpr double MAIN_SCALE_Y = static_cast<double>(684.412F / 160.0F);
    std::array<double, 25> depthNoise;
    Density mainNoise, minNoise, maxNoise;
    const ChunkNoise& noise = m_g->getChunkNoise();
    noise.depthNoise.getRegion<double, 5, 1, 5, 200.0, 1.0, 200.0>(m_g, depthNoise, cellX, 10, cellZ);
    noise.mainPerlinNoise.getRegion<double, 5, CELLS_Y, 5, MAIN_SCALE_XZ, MAIN_SCALE_Y, MAIN_SCALE_XZ>(m_g, mainNoise, cellX, 0, cellZ);
    noise.minLimitPerlinNoise.getRegion<double, 5, CELLS_Y, 5, SCALE, SCALE, SCALE>(m_g, minNoise, cellX, 0, cellZ);
    noise.maxLimitPerlinNoise.getRegion<double, 5, CELLS_Y, 5, SCALE, SCALE, SCALE>(m_g, maxNoise, cellX, 0, cellZ);

    const std::vector<biome_t> biomes = getBiomes(*m_g, 4, cellX - 2, cellZ - 2, 10);
    std::array<HeightAndScale, 100> shapes;
    for (size_t i = 0; i < shapes.size(); ++i) shapes[i] = getHeightAndScale(biomes[i]);

    size_t index = 0;
    size_t depthIndex = 0;
    for (int x = 0; x < 5; ++x) {
        for (int z = 0; z < 5; ++z) {
            float scale = 0.0F;
            float height = 0.0F;
            float weights = 0.0F;
            c_float centerHeight = shapes[static_cast<size_t>(x + 2 + (z + 2) * 10)].height;
            for (int dx = 0; dx < 5; ++dx) {
                for (int dz = 0; dz < 5; ++dz) {
                    const HeightAndScale& near = shapes[static_cast<size_t>(x + dx + (z + dz) * 10)];
                    float weight = std::bit_cast<float>(BIOME_WEIGHTS[static_cast<size_t>(dx + dz * 5)]) / (near.height + 2.0F);
                    if (near.height > centerHeight) weight /= 2.0F;
                    scale += near.scale * weight;
                    height += near.height * weight;
                    weights += weight;
                }
            }
            scale = scale / weights * 0.9F + 0.1F;
            height = (height / weights * 4.0F - 1.0F) / 8.0F;

            double offset = depthNoise[depthIndex++] / 8000.0;
            if (offset < 0.0) offset = -offset * 0.3;
            offset = offset * 3.0 - 2.0;
            if (offset < 0.0) {
                offset = std::max(offset / 2.0, -1.0) / 1.4 / 2.0;
            } else {
                offset = std::min(offset, 1.0) / 8.0;
            }
            c_double center = 8.5 + (static_cast<double>(height) + offset * 0.2) * 8.5 / 8.0 * 4.0;

            for (int y = 0; y < CELLS_Y; ++y, ++index) {
                double falloff = (static_cast<double>(y) - center) * 12.0 * 128.0 / 256.0 / static_cast<double>(scale);
                if (falloff < 0.0) falloff *= 4.0;
                double density = MathHelper::clampedLerp((mainNoise[index] / 10.0 + 1.0) / 2.0,
                                                         minNoise[index] / 512.0, maxNoise[index] / 512.0) - falloff;
                if (y > 13) { // the land ends at the 128 blocks of this version
                    c_auto fade = static_cast<double>(static_cast<float>(y - 13) / 3.0F);
                    density = density * (1.0 - fade) + -10.0 * fade;
                }
                m_density[index] = density;
            }
        }
    }
}


double PillageTerrain::getBorderFalloff(c_int blockX, c_int blockZ) const {
    c_int b = m_g->getWorldCoordinateBounds();
    c_int distX = std::min(std::max(0, blockX + b), std::max(0, b - blockX - 1));
    c_int distZ = std::min(std::max(0, blockZ + b), std::max(0, b - blockZ - 1));
    return static_cast<double>(std::max(0, BORDER - std::min(distX, distZ)) * 4);
}


void PillageTerrain::placeLand() {
    static constexpr double OUTERMOST = BORDER * 4;

    for (int cellX = 0; cellX < 4; ++cellX) {
        for (int cellZ = 0; cellZ < 4; ++cellZ) {
            const double* d00 = &m_density[static_cast<size_t>((cellX * 5 + cellZ) * CELLS_Y)];
            const double* d01 = d00 + CELLS_Y;
            const double* d10 = d00 + 5 * CELLS_Y;
            const double* d11 = d10 + CELLS_Y;

            for (int cellY = 0; cellY < CELLS_Y - 1; ++cellY) {
                double h00 = d00[cellY], h01 = d01[cellY], h10 = d10[cellY], h11 = d11[cellY];
                c_double step00 = (d00[cellY + 1] - h00) * 0.125;
                c_double step01 = (d01[cellY + 1] - h01) * 0.125;
                c_double step10 = (d10[cellY + 1] - h10) * 0.125;
                c_double step11 = (d11[cellY + 1] - h11) * 0.125;

                for (int subY = 0; subY < 8; ++subY) {
                    c_int y = cellY * 8 + subY;
                    double z0 = h00, z1 = h01;
                    c_double stepX0 = (h10 - h00) * 0.25;
                    c_double stepX1 = (h11 - h01) * 0.25;

                    for (int subX = 0; subX < 4; ++subX) {
                        c_int x = cellX * 4 + subX;
                        c_double stepZ = (z1 - z0) * 0.25;
                        double density = z0 - stepZ;

                        for (int subZ = 0; subZ < 4; ++subZ) {
                            c_int z = cellZ * 4 + subZ;
                            density += stepZ;
                            c_double falloff = getBorderFalloff(m_chunkPos.x * 16 + x, m_chunkPos.z * 16 + z);

                            bool isStone = density > falloff;
                            if (falloff == OUTERMOST && y < SEA_LEVEL) isStone = y <= SEA_LEVEL - 10;

                            if (isStone) m_chunk->setBlockId(x, y, z, STONE_ID);
                            else if (y < SEA_LEVEL) m_chunk->setBlockId(x, y, z, STILL_WATER_ID);
                        }
                        z0 += stepX0;
                        z1 += stepX1;
                    }
                    h00 += step00;
                    h01 += step01;
                    h10 += step10;
                    h11 += step11;
                }
            }
        }
    }
}

#pragma endregion

#pragma region Surface

void PillageTerrain::placeSurface() {
    m_rng.setSeed(static_cast<u64>(static_cast<i64>(m_chunkPos.x) * 341873128712LL +
                                   static_cast<i64>(m_chunkPos.z) * 132897987541LL));
    c_int startX = m_chunkPos.x * 16;
    c_int startZ = m_chunkPos.z * 16;
    const std::vector<biome_t> biomes = getBiomes(*m_g, 1, startX, startZ, 16);
    std::array<double, 256> noises;
    // PS4 1.95 uses the same scale (1 / 24) for every level, which is the Wii U formula of getRegion
    m_g->getChunkNoise().surfaceNoise.getRegion<16, 16, 0.0625, 0.0625, 0.5, 1.0>(lce::CONSOLE::WIIU, noises, startX, startZ);

    // like in Java, most surfaces swap x and z inside the chunk
    for (int i = 0; i < 16; ++i) {
        for (int j = 0; j < 16; ++j) {
            const biome_t biome = biomes[static_cast<size_t>(j + i * 16)];
            c_double noise = noises[static_cast<size_t>(j + i * 16)];
            c_int blockX = startX + i;
            c_int blockZ = startZ + j;

            switch (biome) {
                case mesa: case mesa_plateau_stone: case mesa_plateau:
                case mesa_bryce: case mesa_plateau_stone_mutated: case mesa_plateau_mutated:
                    buildBadlands(biome, blockX, blockZ, noise);
                    continue;
                case frozen_ocean: case deep_frozen_ocean:
                    buildIceberg(blockX, blockZ, noise);
                    break;
                case swampland: case swampland_mutated:
                    buildSwampWater(j, i, blockX, blockZ);
                    break;
                default:
                    break;
            }
            buildColumn(j, i, getSurface(biome, blockX, blockZ, noise), noise);
        }
    }
}


PillageTerrain::Surface PillageTerrain::getSurface(const biome_t biome, c_int blockX, c_int blockZ, c_double noise) const {
    Surface s{block(GRASS_ID), block(DIRT_ID), block(GRAVEL_ID), 8, 0.5F};
    if (const Biome* b = Biome::getBiomeForId(biome); b != nullptr) {
        s.top = b->m_topBlock;
        s.filler = b->m_fillerBlock;
        s.temperature = b->m_temperature;
    }

    switch (biome) {
        case warm_ocean: case deep_warm_ocean: case lukewarm_ocean:
            s.seaFloor = block(SAND_ID);
            s.seaFloorDepth = 4;
            break;
        case deep_lukewarm_ocean:
            s.seaFloor = block(SAND_ID);
            break;
        case frozen_ocean: case deep_frozen_ocean:
            s.temperature = getFrozenOceanTemperature(blockX, blockZ);
            break;
        case extreme_hills_mutated: case extreme_hills_plus_trees_mutated:
            s.top = block(GRASS_ID);
            s.filler = block(DIRT_ID);
            if (noise < -1.0 || noise > 2.0) s.top = s.filler = block(GRAVEL_ID);
            else if (noise > 1.0) s.top = s.filler = block(STONE_ID);
            break;
        case extreme_hills:
            s.top = block(GRASS_ID);
            s.filler = block(DIRT_ID);
            if (noise > 1.0) s.top = s.filler = block(STONE_ID);
            break;
        case extreme_hills_edge: case extreme_hills_plus_trees:
            s.top = block(GRASS_ID);
            s.filler = block(DIRT_ID);
            break;
        case mega_taiga: case mega_taiga_hills: case mega_spruce_taiga: case redwood_taiga_hills_mutated:
            s.top = block(GRASS_ID);
            s.filler = block(DIRT_ID);
            if (noise > 1.75) s.top = block(DIRT_ID, 1);       // coarse dirt
            else if (noise > -0.95) s.top = block(DIRT_ID, 2); // podzol
            break;
        case savanna_mutated: case shattered_savanna_plateau:
            s.top = block(GRASS_ID);
            s.filler = block(DIRT_ID);
            if (noise > 1.75) s.top = s.filler = block(STONE_ID);
            else if (noise > -0.5) s.top = block(DIRT_ID, 1);
            break;
        default:
            break;
    }
    return s;
}


void PillageTerrain::buildColumn(c_int x, c_int z, const Surface& surface, c_double noise) {
    Block top = surface.top;
    Block filler = surface.filler;
    c_int depth = static_cast<int>(noise / 3.0 + 3.0 + m_rng.nextDouble() * 0.25);
    int left = -1;

    for (int y = TOP_Y; y >= 0; --y) {
        if (m_rng.nextInt(2) + 1 >= y) {
            m_chunk->setBlockId(x, y, z, BEDROCK_ID);
            continue;
        }
        c_int id = m_chunk->getBlockId(x, y, z);
        if (id == AIR_ID) {
            left = -1;
            continue;
        }
        if (id != STONE_ID) continue;

        if (left == -1) {
            if (depth < 1) {
                top = block(AIR_ID);
                filler = block(STONE_ID);
            } else if (y >= SEA_LEVEL - 4 && y <= SEA_LEVEL + 1) {
                top = surface.top;
                filler = surface.filler;
            }
            left = depth;
            if (y < SEA_LEVEL && top.getID() == AIR_ID) {
                top = block(surface.temperature < 0.15F ? ICE_ID : STILL_WATER_ID);
            }
            if (y >= SEA_LEVEL - 1) {
                m_chunk->setBlock(x, y, z, top);
            } else if (y < SEA_LEVEL - surface.seaFloorDepth) {
                top = block(AIR_ID);
                filler = block(STONE_ID);
                m_chunk->setBlock(x, y, z, surface.seaFloor);
            } else {
                m_chunk->setBlock(x, y, z, filler);
            }
        } else if (left > 0) {
            m_chunk->setBlock(x, y, z, filler);
            if (--left == 0 && depth > 1 && filler.getID() == SAND_ID) {
                left = m_rng.nextInt(4) + std::max(0, y - SEA_LEVEL);
                filler = block(filler.getDataTag() == 1 ? RED_SANDSTONE_ID : SANDSTONE_ID);
            }
        }
    }
}


void PillageTerrain::buildSwampWater(c_int x, c_int z, c_int blockX, c_int blockZ) {
    c_double noise = patchNoise().getValue(blockX * 0.25, blockZ * 0.25);
    if (noise <= 0.0) return;

    for (int y = TOP_Y; y >= 0; --y) {
        c_int id = m_chunk->getBlockId(x, y, z);
        if (id == AIR_ID) continue;
        if (y == SEA_LEVEL - 1 && id != STILL_WATER_ID) {
            m_chunk->setBlockId(x, y, z, STILL_WATER_ID);
            if (noise < 0.12) m_chunk->setBlockId(x, y + 1, z, LILY_PAD_ID);
        }
        break;
    }
}


float PillageTerrain::getFrozenOceanTemperature(c_int blockX, c_int blockZ) {
    c_float noise = static_cast<float>(frozenOceanNoise().getValue(blockX * 0.05, blockZ * 0.05)) +
                    static_cast<float>(patchNoise().getValue(blockX * 0.2, blockZ * 0.2));
    if (noise >= 0.3F) return 0.0F;
    return static_cast<float>(patchNoise().getValue(blockX * 0.09, blockZ * 0.09)) < 0.8F ? 0.2F : 0.0F;
}


void PillageTerrain::buildIceberg(c_int blockX, c_int blockZ, c_double noise) {
    c_int x = blockX & 15; // not swapped here
    c_int z = blockZ & 15;
    c_auto size = static_cast<float>(std::min(std::fabs(noise), m_icebergNoise.getValue(blockX * 0.1, blockZ * 0.1)));

    int top = 0;
    int bottom = TOP_Y + 1; // no ice under water
    if (size > 1.8F) {
        c_auto roof = static_cast<float>(m_icebergRoofNoise.getValue(0.9765625 * blockX, 0.9765625 * blockZ));
        float height = std::min(size * size * 0.8F, std::ceil(std::fabs(roof) * 40.0F) + 14.0F);
        if (getFrozenOceanTemperature(blockX, blockZ) > 0.1F) height -= 2.0F;
        top = static_cast<int>(height + 64.0F);
        c_float low = 64.0F - height - 7.0F;
        if (low != 0.0F) bottom = static_cast<int>(low);
    }

    c_int maxSnow = m_rng.nextInt(4) + 2;
    c_int snowLine = SEA_LEVEL + 18 + m_rng.nextInt(10);
    int snow = 0;
    for (int y = TOP_Y; y >= 0; --y) {
        if (m_rng.nextInt(2) + 1 >= y) {
            m_chunk->setBlockId(x, y, z, BEDROCK_ID);
            continue;
        }
        c_int id = m_chunk->getBlockId(x, y, z);
        bool isIce = false;
        if (id == AIR_ID) {
            isIce = y < top && m_rng.nextFloat() > 0.01F;
        } else if (id == STILL_WATER_ID) {
            isIce = y > bottom && y < SEA_LEVEL && m_rng.nextFloat() > 0.15F;
        }
        if (!isIce) continue;

        if (y > snowLine && snow <= maxSnow) {
            m_chunk->setBlockId(x, y, z, SNOW_BLOCK_ID);
            ++snow;
        } else {
            m_chunk->setBlockId(x, y, z, PACKED_ICE_ID);
        }
    }
}

#pragma endregion

#pragma region Badlands

void PillageTerrain::setBands() {
    RNG rng;
    rng.setSeed(static_cast<u64>(m_g->getWorldSeed()));
    m_bands.blocks.assign(64, block(HARDENED_CLAY_ID));
    m_bands.offset.setNoiseGeneratorPerlin(rng);

    for (int y = 0; y < 64; ++y) {
        y += rng.nextInt(5) + 1;
        if (y < 64) m_bands.blocks[static_cast<size_t>(y)] = clay(ORANGE);
    }

    c_auto addBands = [&](c_int color, c_int minHeight) {
        c_int count = rng.nextInt(4) + 2;
        for (int i = 0; i < count; ++i) {
            c_int height = rng.nextInt(3) + minHeight;
            c_int start = rng.nextInt(64);
            for (int y = start; y < 64 && y < start + height; ++y) m_bands.blocks[static_cast<size_t>(y)] = clay(color);
        }
    };
    addBands(YELLOW, 1);
    addBands(BROWN, 2);
    addBands(RED, 1);

    c_int count = rng.nextInt(3) + 3;
    int y = 0;
    for (int i = 0; i < count; ++i) {
        y += rng.nextInt(16) + 4;
        if (y >= 64) continue;
        m_bands.blocks[static_cast<size_t>(y)] = clay(WHITE);
        if (y > 1 && rng.nextBoolean()) m_bands.blocks[static_cast<size_t>(y - 1)] = clay(SILVER);
        if (y < 63 && rng.nextBoolean()) m_bands.blocks[static_cast<size_t>(y + 1)] = clay(SILVER);
    }
}


void PillageTerrain::buildBadlands(const biome_t biome, c_int blockX, c_int blockZ, c_double noise) {
    c_int x = blockZ & 15;
    c_int z = blockX & 15;
    c_bool hasPillars = biome == mesa_bryce;
    c_bool hasGrass = biome == mesa_plateau_stone || biome == mesa_plateau_stone_mutated;

    int pillarTop = 0;
    if (hasPillars) {
        c_double noiseX = (blockX & ~15) + (blockZ & 15);
        c_double noiseZ = (blockZ & ~15) + (blockX & 15);
        c_double size = std::min(std::fabs(noise), m_pillarNoise.getValue(noiseX * 0.25, noiseZ * 0.25));
        if (size > 0.0) {
            c_double roof = m_pillarRoofNoise.getValue(noiseX * 0.001953125, noiseZ * 0.001953125);
            pillarTop = static_cast<int>(std::min(size * size * 2.5, std::ceil(std::fabs(roof) * 50.0) + 14.0) + 64.0);
        }
    }

    c_double bandNoise = blockX * 0.001953125;
    c_int offset = static_cast<int>(std::floor(m_bands.offset.getValue(bandNoise, bandNoise) * 2.0 + 0.5));
    c_auto getBand = [&](c_int y) { return m_bands.blocks[static_cast<size_t>((offset + y + 64) % 64)]; };

    c_double thirdNoise = noise / 3.0;
    c_int depth = static_cast<int>(m_rng.nextDouble() * 0.25 + (thirdNoise + 3.0));
    c_bool isPlain = std::cos(thirdNoise * 3.141592653589793) > 0.0;
    bool isStone = false;     // the layer is too thin for clay
    bool isUnderSand = false;
    int left = -1;
    int placed = 0;

    for (int y = TOP_Y; y >= 0; --y) {
        if (y < pillarTop && m_chunk->getBlockId(x, y, z) == AIR_ID) m_chunk->setBlockId(x, y, z, STONE_ID);
        if (m_rng.nextInt(2) + 1 >= y) {
            m_chunk->setBlockId(x, y, z, BEDROCK_ID);
            continue;
        }
        if (placed > 14 && !hasPillars) continue;
        c_int id = m_chunk->getBlockId(x, y, z);
        if (id == AIR_ID) {
            left = -1;
            continue;
        }
        if (id != STONE_ID) continue;

        if (left == -1) {
            if (depth < 1) isStone = true;
            else if (y >= SEA_LEVEL - 4 && y <= SEA_LEVEL + 1) isStone = false;
            left = depth + std::max(0, y - SEA_LEVEL);

            isUnderSand = false;
            if (y < SEA_LEVEL - 1) {
                m_chunk->setBlock(x, y, z, isStone ? block(STONE_ID) : clay(ORANGE));
            } else if (hasGrass && y > 86 + depth * 2) {
                m_chunk->setBlock(x, y, z, isPlain ? block(DIRT_ID, 1) : block(GRASS_ID));
            } else if (y > SEA_LEVEL + 3 + depth) {
                if (y < SEA_LEVEL + 1) m_chunk->setBlock(x, y, z, clay(ORANGE));
                else m_chunk->setBlock(x, y, z, isPlain ? block(HARDENED_CLAY_ID) : getBand(y));
            } else {
                m_chunk->setBlock(x, y, z, block(SAND_ID, 1));
                isUnderSand = true;
            }
        } else if (left > 0) {
            --left;
            m_chunk->setBlock(x, y, z, isUnderSand ? clay(ORANGE) : getBand(y));
        }
        ++placed;
    }
}

#pragma endregion
