#include "include/doctest.h"

#include <map>
#include <memory>

#include "lce/blocks/__include.hpp"
#include "terrain/Chunk.hpp"
#include "terrain/biomes/biome.hpp"
#include "terrain/generator.hpp"

using namespace lce::blocks;

/// {block, data} -> how many blocks of the chunk
using Counts = std::map<std::pair<int, int>, int>;

static Counts countBlocks(const i64 seed, const lce::BIOMESCALE scale, const Pos2D pos) {
    Biome::registerBiomes();
    const Generator g(lce::CONSOLE::PS4, LCEVERSION::PILLAGE, seed, lce::WORLDSIZE::CLASSIC, scale);
    const std::unique_ptr<ChunkPrimer> chunk(Chunk::provideNewChunk(g, pos));

    Counts counts;
    for (int x = 0; x < 16; ++x)
        for (int z = 0; z < 16; ++z)
            for (int y = 0; y < 256; ++y) {
                const lce::BlockState block = chunk->getBlock(x, y, z);
                if (block.getID() != AIR_ID) ++counts[{block.getID(), block.getDataTag()}];
            }
    return counts;
}

// The counts are from the PS4 1.95 game code
TEST_SUITE("Terrain_1_95") {

    TEST_CASE("iceberg") {
        const Counts expected = {{{STONE_ID, 0}, 7843}, {{BEDROCK_ID, 0}, 704}, {{STILL_WATER_ID, 0}, 6168},
                                 {{GRAVEL_ID, 0}, 256}, {{SNOW_BLOCK_ID, 0}, 2}, {{PACKED_ICE_ID, 0}, 2043}};
        CHECK(countBlocks(-7363658318171358612LL, lce::BIOMESCALE::LARGE, {4, -6}) == expected);
    }

    TEST_CASE("badlands with pillars") {
        const Counts expected = {{{STONE_ID, 0}, 15121}, {{BEDROCK_ID, 0}, 651},
                                 {{STAINED_HARDENED_CLAY_ID, 0}, 226}, {{STAINED_HARDENED_CLAY_ID, 1}, 503},
                                 {{STAINED_HARDENED_CLAY_ID, 8}, 268}, {{STAINED_HARDENED_CLAY_ID, 12}, 1023},
                                 {{STAINED_HARDENED_CLAY_ID, 14}, 502}, {{HARDENED_CLAY_ID, 0}, 2986}};
        CHECK(countBlocks(-4187826136511599541LL, lce::BIOMESCALE::LARGE, {18, 0}) == expected);
    }

    TEST_CASE("sand on the floor of a lukewarm ocean") {
        const Counts expected = {{{STONE_ID, 0}, 11168}, {{BEDROCK_ID, 0}, 635}, {{STILL_WATER_ID, 0}, 4069},
                                 {{SAND_ID, 0}, 243}, {{GRAVEL_ID, 0}, 13}};
        CHECK(countBlocks(-4719853325449632674LL, lce::BIOMESCALE::LARGE, {13, 2}) == expected);
    }

    TEST_CASE("high mountains end below 128") {
        const Counts expected = {{{STONE_ID, 0}, 23248}, {{GRASS_ID, 0}, 256}, {{DIRT_ID, 0}, 458}, {{BEDROCK_ID, 0}, 637}};
        CHECK(countBlocks(5470293735777771759LL, lce::BIOMESCALE::LARGE, {-9, 23}) == expected);
    }

    TEST_CASE("bamboo jungle hills are flat") {
        const Counts expected = {{{STONE_ID, 0}, 15334}, {{GRASS_ID, 0}, 256}, {{DIRT_ID, 0}, 531}, {{BEDROCK_ID, 0}, 629}};
        CHECK(countBlocks(-329661855349431951LL, lce::BIOMESCALE::MEDIUM, {-11, 20}) == expected);
    }

    TEST_CASE("swamp water and lily pads") {
        const Counts expected = {{{STONE_ID, 0}, 14356}, {{GRASS_ID, 0}, 69}, {{DIRT_ID, 0}, 877},
                                 {{BEDROCK_ID, 0}, 639}, {{STILL_WATER_ID, 0}, 187}, {{LILY_PAD_ID, 0}, 13}};
        CHECK(countBlocks(-8178004526112471063LL, lce::BIOMESCALE::MEDIUM, {-7, -11}) == expected);
    }
}
