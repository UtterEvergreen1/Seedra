#include "include/doctest.h"

#include <map>
#include <memory>

#include "lce/blocks/__include.hpp"
#include "terrain/Chunk.hpp"
#include "terrain/World.hpp"
#include "terrain/biomes/biome.hpp"
#include "terrain/generator.hpp"

using namespace lce::blocks;

/// how many blocks of one kind became another one: {before, after} -> count
using Changes = std::map<std::pair<int, int>, int>;

static Changes carveChunk(const i64 seed, const lce::BIOMESCALE scale, const Pos2D pos) {
    Biome::registerBiomes();
    Generator g(lce::CONSOLE::PS4, LCEVERSION::PILLAGE, seed, lce::WORLDSIZE::CLASSIC, scale);
    World world(&g);
    const std::unique_ptr<ChunkPrimer> before(Chunk::provideNewChunk(g, pos));
    ChunkPrimer* after = Chunk::provideNewChunk(g, pos);
    world.addChunk(pos, after);
    Chunk::populateCaves(world, pos);

    Changes changes;
    for (int x = 0; x < 16; ++x)
        for (int z = 0; z < 16; ++z)
            for (int y = 0; y < 256; ++y) {
                const int a = before->getBlockId(x, y, z);
                const int b = after->getBlockId(x, y, z);
                if (a != b) ++changes[{a, b}];
            }
    return changes;
}

// The counts are from the PS4 1.95 game code
TEST_SUITE("Carver_1_95") {

    TEST_CASE("caves next to an ocean: a tunnel ended by an ocean has no branches") {
        const Changes expected = {{{STONE_ID, AIR_ID}, 36}, {{STONE_ID, STILL_LAVA_ID}, 10}};
        CHECK(carveChunk(1535132644386981093LL, lce::BIOMESCALE::SMALL, {3, 15}) == expected);
    }

    TEST_CASE("underwater caves and ravines") {
        const Changes expected = {{{STONE_ID, STILL_WATER_ID}, 538},
                                  {{STONE_ID, STILL_LAVA_ID}, 191},
                                  {{STONE_ID, OBSIDIAN_ID}, 19},
                                  {{STONE_ID, MAGMA_BLOCK_ID}, 12}};
        CHECK(carveChunk(6425179856112732765LL, lce::BIOMESCALE::SMALL, {-8, 17}) == expected);
    }

    TEST_CASE("ravine") {
        const Changes expected = {{{STONE_ID, AIR_ID}, 144}};
        CHECK(carveChunk(-7008893353206748498LL, lce::BIOMESCALE::MEDIUM, {21, 0}) == expected);
    }
}
