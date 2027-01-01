#include "include/doctest.h"

#include <map>
#include <memory>

#include "common/AreaRange.hpp"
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

static void checkWorldMatchesPerChunk(const lce::CONSOLE console, const LCEVERSION version, const i64 seed,
                                      const lce::BIOMESCALE scale, const AreaRange& range, const bool hasWaterCaves) {
    Biome::registerBiomes();
    Generator g(console, version, seed, lce::WORLDSIZE::CLASSIC, scale);

    World perChunkWorld(&g);
    perChunkWorld.createChunks(range);
    for (const Pos2D chunkPos : range) {
        Chunk::populateCaves(perChunkWorld, chunkPos, true);
    }

    World batchedWorld(&g);
    batchedWorld.createChunks(range);
    batchedWorld.decorateCaves(range, hasWaterCaves);

    int mismatches = 0;
    for (const Pos2D chunkPos : range) {
        const ChunkPrimer* a = perChunkWorld.getChunk(chunkPos);
        const ChunkPrimer* b = batchedWorld.getChunk(chunkPos);
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
        for (int x = 0; x < 16; ++x) {
            for (int z = 0; z < 16; ++z) {
                for (int y = 0; y < 128; ++y) {
                    if (a->getBlockId(x, y, z) != b->getBlockId(x, y, z)) {
                        ++mismatches;
                    }
                }
            }
        }
    }
    CHECK(mismatches == 0);
}

// The counts are from the PS4 1.95 game code (PR #27)
TEST_SUITE("Carver_1_95") {

    TEST_CASE("caves next to an ocean: a tunnel ended by an ocean has no branches") {
        const Changes expected = {{{STONE_ID, AIR_ID}, 36}, {{STONE_ID, STILL_LAVA_ID}, 10}};
        CHECK(carveChunk(1535132644386981093LL, lce::BIOMESCALE::SMALL, {3, 15}) == expected);
    }

    TEST_CASE("underwater caves and ravines") {
        const Changes expected = {{{STONE_ID, STILL_WATER_ID}, 445},
                                  {{STONE_ID, STILL_LAVA_ID}, 9},
                                  {{STONE_ID, OBSIDIAN_ID}, 25},
                                  {{STONE_ID, MAGMA_BLOCK_ID}, 11}};
        CHECK(carveChunk(-1131492978200911993LL, lce::BIOMESCALE::SMALL, {21, 13}) == expected);
    }

    TEST_CASE("ravine") {
        const Changes expected = {{{STONE_ID, AIR_ID}, 144}};
        CHECK(carveChunk(-7008893353206748498LL, lce::BIOMESCALE::MEDIUM, {21, 0}) == expected);
    }
}

TEST_SUITE("Carver_WorldParity") {

    TEST_CASE("World::decorateCaves matches Chunk::populateCaves bit-for-bit on PILLAGE") {
        // Covers positive and negative coordinates, oceans, deep magma/obsidian, and branches
        checkWorldMatchesPerChunk(lce::CONSOLE::PS4, LCEVERSION::PILLAGE, 4174LL,
                                  lce::BIOMESCALE::SMALL, AreaRange({-6, -6}, {6, 6}), true);
        checkWorldMatchesPerChunk(lce::CONSOLE::PS4, LCEVERSION::PILLAGE, -1131492978200911993LL,
                                  lce::BIOMESCALE::SMALL, AreaRange({16, 8}, {24, 16}), true);
        checkWorldMatchesPerChunk(lce::CONSOLE::PS4, LCEVERSION::PILLAGE, 1535132644386981093LL,
                                  lce::BIOMESCALE::SMALL, AreaRange({0, 11}, {7, 18}), true);
    }

    TEST_CASE("World::decorateCaves matches Chunk::populateCaves bit-for-bit on AQUATIC (PS4 and Xbox360)") {
        checkWorldMatchesPerChunk(lce::CONSOLE::PS4, LCEVERSION::AQUATIC, 12345LL,
                                  lce::BIOMESCALE::SMALL, AreaRange({-6, -6}, {6, 6}), true);
        checkWorldMatchesPerChunk(lce::CONSOLE::XBOX360, LCEVERSION::AQUATIC, -987654321LL,
                                  lce::BIOMESCALE::MEDIUM, AreaRange({-5, -5}, {5, 5}), true);
    }

    TEST_CASE("World::decorateCaves matches Chunk::populateCaves bit-for-bit on ELYTRA (pre-aquatic)") {
        checkWorldMatchesPerChunk(lce::CONSOLE::WIIU, LCEVERSION::ELYTRA, 2143553818LL,
                                  lce::BIOMESCALE::SMALL, AreaRange({-5, -5}, {5, 5}), false);
    }
}
