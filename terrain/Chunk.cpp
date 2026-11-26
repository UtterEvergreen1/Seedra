#include "Chunk.hpp"
#include "World.hpp"

#include "structures/gen/village/village.hpp"
#include "structures/placement/mineshaft.hpp"
#include "structures/placement/stronghold.hpp"

#include "terrain/carve/CaveGenerator.hpp"
#include "terrain/carve/ChunkGenerator.hpp"
#include "terrain/carve/RavineGenerator.hpp"
#include "terrain/carve/WaterCaveGenerator.hpp"
#include "terrain/carve/WaterRavineGenerator.hpp"

#include "common/timer.hpp"
#include "structures/gen2/ocean_monument/OceanMonumentPieces.hpp"
#include "terrain/decorators/WorldGenDungeons.hpp"
#include "terrain/decorators/WorldGenLakes.hpp"
#include "terrain/decorators/WorldGenMinable.hpp"
#include "terrain/decorators/WorldGenFlowers.hpp"
#include "terrain/decorators/WorldGenTallGrass.hpp"
#include "terrain/decorators/WorldGenDeadBush.hpp"
#include "terrain/decorators/WorldGenReed.hpp"
#include "terrain/decorators/WorldGenCactus.hpp"
#include "terrain/decorators/WorldGenLiquids.hpp"
#include "terrain/decorators/WorldGenTrees.hpp"
#include "terrain/decorators/WorldGenBirchTree.hpp"
#include "terrain/decorators/WorldGenBigTree.hpp"
#include "terrain/decorators/WorldGenTaiga1.hpp"
#include "terrain/decorators/WorldGenTaiga2.hpp"
#include "terrain/biomes/beta_biomes.hpp"

namespace Chunk {
    void provideChunk(ChunkPrimer *chunkPrimer, const Generator &g, const Pos2D& chunkPos) {
        ChunkGeneratorOverWorld chunk(g);
        chunkPrimer->isModifying.store(true);
        chunk.provideChunk(chunkPrimer, chunkPos);
        chunkPrimer->isModifying.store(false);
    }

    ChunkPrimer* provideNewChunk(const Generator& g, const Pos2D& chunkPos) {
        auto* chunkPrimer = new ChunkPrimer();
        provideChunk(chunkPrimer, g, chunkPos);
        return chunkPrimer;
    }



    MU void populateCaves(World& world, Pos2D chunkPos) {
        // Timer start;
        // std::cout << "[Start] CavePop: " << chunkPos << "\n";
        ChunkPrimer* chunkPrimer = world.getChunk(chunkPos);
        if (chunkPrimer == nullptr || chunkPrimer->isModifying.load() || chunkPrimer->stage != Stage::STAGE_WATER_CAVES) {
            return;
        }

        chunkPrimer->isModifying.store(true);
        bool accurate = true;

        if (world.getGenerator()->getLCEVersion() != LCEVERSION::AQUATIC &&
            (chunkPrimer->stage == Stage::STAGE_TERRAIN ||
            chunkPrimer->stage == Stage::STAGE_WATER_CAVES || 
            chunkPrimer->stage == Stage::STAGE_WATER_RAVINES)) {
            chunkPrimer->stage = Stage::STAGE_CAVES;
        }
        
        const Pos2D seedMultiplierWaterCaves = AbstractWaterCaveGen::getSeedMultiplier(world.getGenerator());
        if (chunkPrimer->stage == Stage::STAGE_WATER_CAVES) {
            chunkPrimer->stage = Stage::STAGE_WATER_RAVINES;
            WaterCaveGenerator waterCaveGenerator(world);
            waterCaveGenerator.setupRNG(seedMultiplierWaterCaves, chunkPos);
            waterCaveGenerator.generateUnderwater(chunkPrimer, chunkPos, accurate);
        }
        

        if (chunkPrimer->stage == Stage::STAGE_WATER_RAVINES) {
            chunkPrimer->stage = Stage::STAGE_CAVES;
            WaterRavineGenerator waterRavineGenerator(world);
            waterRavineGenerator.setupRNG(seedMultiplierWaterCaves, chunkPos);
            waterRavineGenerator.generateUnderwater(chunkPrimer, chunkPos, accurate);
        }
        
        const Pos2DTemplate<i64> seedMultiplierCaves = AbstractMapGen::getSeedMultiplier(world.getGenerator());
        if (chunkPrimer->stage == Stage::STAGE_CAVES) {
            chunkPrimer->stage = Stage::STAGE_RAVINES;
            CaveGenerator caveGenerator(world);
            caveGenerator.setupRNG(seedMultiplierCaves, chunkPos);
            caveGenerator.generate(chunkPrimer, chunkPos, accurate);
        }
        
        
        if (chunkPrimer->stage == Stage::STAGE_RAVINES) {
            chunkPrimer->stage = Stage::STAGE_STRUCTURE;
            RavineGenerator ravineGenerator(world);
            ravineGenerator.setupRNG(seedMultiplierCaves, chunkPos);
            ravineGenerator.generate(chunkPrimer, chunkPos, accurate);
        }
        chunkPrimer->isModifying.store(false);

        // std::cout << "[Stop ] CavePop: " << chunkPos << " | " << start.getSeconds() << "\n";
        // chunkPrimer->generateSkylightMap();
    }


    MU void populateLight(World& world, Pos2D chunkPos) {
        ChunkPrimer* chunkPrimer = world.getChunk({chunkPos.x, chunkPos.z});

        chunkPrimer->generateSkylightMap();
        chunkPrimer->stage = Stage::STAGE_STRUCTURE;
    }



    void populateChunk(World& world, Pos2D chunkPos) {
        const ChunkPrimer* chunk = world.getChunk({chunkPos.x, chunkPos.z - 1});
        const ChunkPrimer* chunk1 = world.getChunk({chunkPos.x + 1, chunkPos.z});
        const ChunkPrimer* chunk2 = world.getChunk({chunkPos.x, chunkPos.z + 1});
        const ChunkPrimer* chunk3 = world.getChunk({chunkPos.x - 1, chunkPos.z});
        // Checks if caves are done on adj chunks before decorating

        //south-east
        if (chunk1 && chunk2 && chunk1->stage >= Stage::STAGE_STRUCTURE && chunk2->stage >= Stage::STAGE_STRUCTURE) {
            ChunkPrimer* chunk4 = world.getChunk({chunkPos.x + 1, chunkPos.z + 1});
            if (chunk4 != nullptr && chunk4->stage >= Stage::STAGE_STRUCTURE) {
                populateCaves(world, chunkPos);
                // populateLight(world, g, chunkPos.x, chunkPos.z);
                populateStructures(world, chunkPos);
                populateDecorations(world, chunkPos);
            }
        }

        //south-west
        if (chunk3 && chunk2 && chunk3->stage >= Stage::STAGE_STRUCTURE && chunk2->stage >= Stage::STAGE_STRUCTURE) {
            ChunkPrimer* chunk4 = world.getChunk({chunkPos.x - 1, chunkPos.z + 1});
            if (chunk4 != nullptr && chunk4->stage >= Stage::STAGE_STRUCTURE) {
                populateCaves(world, chunkPos);
                // populateLight(world, g, chunkPos.x, chunkPos.z);
                Pos2D newPos(chunkPos.x - 1, chunkPos.z);
                populateStructures(world, newPos);
                populateDecorations(world, newPos);
            }
        }

        //north-east
        if (chunk && chunk1 && chunk->stage >= Stage::STAGE_STRUCTURE && chunk1->stage >= Stage::STAGE_STRUCTURE) {
            ChunkPrimer* chunk4 = world.getChunk({chunkPos.x + 1, chunkPos.z - 1});
            if (chunk4 != nullptr && chunk4->stage >= Stage::STAGE_STRUCTURE) {
                populateCaves(world, chunkPos);
                // populateLight(world, g, chunkPos.x, chunkPos.z);
                Pos2D newPos(chunkPos.x, chunkPos.z - 1);
                populateStructures(world, newPos);
                populateDecorations(world, newPos);
            }
        }

        //north-west
        if (chunk && chunk3 && chunk->stage >= Stage::STAGE_STRUCTURE && chunk3->stage >= Stage::STAGE_STRUCTURE) {
            ChunkPrimer* chunk4 = world.getChunk({chunkPos.x - 1, chunkPos.z - 1});
            if (chunk4 != nullptr && chunk4->stage >= Stage::STAGE_STRUCTURE) {
                populateCaves(world, chunkPos);
                // populateLight(world, g, chunkPos.x, chunkPos.z);
                Pos2D newPos(chunkPos.x - 1, chunkPos.z - 1);
                populateStructures(world, newPos);
                populateDecorations(world, newPos);
            }
        }
    }


    /*
     structure order after caves:
     mineshaft
     village
     stronghold
     scattered_feature
     ocean ruin
     ocean monument
     woodland mansion
     shipwreck
     buried treasure
     */
    void populateStructures(World& world, Pos2D chunkPos) {
        ChunkPrimer* chunk = world.getChunk(chunkPos);
        if (!chunk || chunk->isModifying.load() || chunk->stage != Stage::STAGE_STRUCTURE) {
            return;
        }
        chunk->isModifying.store(true);

        chunk->decorateRng = RNG::getPopulationSeed(world.getGenerator()->getWorldSeed(), chunkPos.x, chunkPos.z);

        auto chunkBB = BoundingBox::makeChunkBox(chunkPos.x, chunkPos.z);

        if (GENERATE_MINESHAFTS) {
            for (auto& mineshaft : world.mineshafts) {
                if (chunkBB.intersects(mineshaft.getStructureBB())) {
                    for (int ip = 0; ip < mineshaft.getPieceCount(); ip++) {
                        StructureComponent& piece = mineshaft.getPiece(ip);
                        if (chunkBB.intersects(piece)) {
                            build::mineshaft::addComponentParts(world, chunk->decorateRng, chunkBB, piece);
                        }
                    }
                }
            }
        }

        if (GENERATE_VILLAGES) {
            for (auto& village : world.villages) {
                if (chunkBB.intersects(village.getStructureBB())) {
                    for (int ip = 0; ip < village.getPieceCount(); ip++) {
                        auto& piece = village.getPiece(ip);
                        if (chunkBB.intersects(piece)) {
                            build::village::addComponentParts(world, chunk->decorateRng, chunkBB, piece);
                        }
                    }
                }
            }
        }

        if (GENERATE_STRONGHOLDS) {
            for (auto& stronghold : world.strongholds) {
                if (chunkBB.intersects(stronghold.getStructureBB())) {
                    for (int ip = 0; ip < stronghold.getPieceCount(); ip++) {
                        StructureComponent& piece = stronghold.getPiece(ip);
                        if (chunkBB.intersects(piece)) {
                            build::stronghold::addComponentParts(world, chunk->decorateRng, chunkBB, piece);
                        }
                    }
                }
            }
        }

        if (GENERATE_SCATTERED_FEATURES) {
            for (auto& feature : world.scattered_features) {
                if (feature->intersects(chunkBB)) {
                    // feature->fillWithBlocks(world, chunkBB, )
                    feature->addComponentParts(world, chunk->decorateRng, chunkBB);
                }
            }
        }

        if (GENERATE_OCEAN_MONUMENTS) {
            for (auto& _monument : world.monuments) {
                auto* monument = reinterpret_cast<OceanMonumentPieces::MonumentBuilding*>(_monument);
                if (chunkBB.intersects(*monument)) {
                    monument->addComponentParts(world, chunk->decorateRng, chunkBB);
                }
            }
        }

        for (auto& feature : world.wm_pieces) {
            if (feature.intersects(chunkBB)) {
                feature.addComponentParts(world, chunk->decorateRng, chunkBB);
            }
        }


        chunk->stage = Stage::STAGE_DECORATE;
        chunk->isModifying.store(false);
    }



    void populateDecorations(World& world, Pos2D chunkPos) {

        ChunkPrimer* chunk = world.getChunk(chunkPos);
        if (!chunk || chunk->isModifying.load() || chunk->stage != Stage::STAGE_DECORATE) {
            return;
        }
        chunk->isModifying.store(true);

        Generator* g = world.getGenerator();
        RNG& rng = chunk->decorateRng;
        const int baseX = chunkPos.x << 4;
        const int baseZ = chunkPos.z << 4;

        // ---------------------------------------------------------------------------------------
        // beta 1.6.6 ChunkProviderGenerate.populate, drawn from ONE sequential stream in this exact
        // order.  The old code called FeaturePositions::*, which reseeds a fresh RNG per feature and
        // therefore consumed draws in a different order than beta (and it was commented out entirely,
        // which is why no lake ever appeared).
        // ---------------------------------------------------------------------------------------

        // water lake: this gate is the very first draw of the chunk's populate stream
        if (rng.nextInt(4) == 0) {
            const int lx = baseX + rng.nextInt(16) + 8;
            const int ly = rng.nextInt(128);
            const int lz = baseZ + rng.nextInt(16) + 8;
            WorldGenLakes(g, lce::BlocksInit::STILL_WATER.getState())
                    .generate(&world, rng, Pos3D(lx, ly, lz));
        }

        // lava lake
        if (rng.nextInt(8) == 0) {
            const int lx = baseX + rng.nextInt(16) + 8;
            const int ly = rng.nextInt(rng.nextInt(120) + 8);
            const int lz = baseZ + rng.nextInt(16) + 8;
            if (ly < 64 || rng.nextInt(10) == 0) {
                WorldGenLakes(g, lce::BlocksInit::STILL_LAVA.getState())
                        .generate(&world, rng, Pos3D(lx, ly, lz));
            }
        }

        // 8 dungeons
        for (int i = 0; i < 8; ++i) {
            const int dx = baseX + rng.nextInt(16) + 8;
            const int dy = rng.nextInt(128);
            const int dz = baseZ + rng.nextInt(16) + 8;
            WorldGenDungeons().generate(&world, rng, Pos3D(dx, dy, dz));
        }

        // 10 clay deposits
        for (int i = 0; i < 10; ++i) {
            const int cx = baseX + rng.nextInt(16);
            const int cy = rng.nextInt(128);
            const int cz = baseZ + rng.nextInt(16);
            WorldGenClay(32).generate(&world, rng, Pos3D(cx, cy, cz));
        }

        // =======================================================================================
        // beta 1.6.6 ChunkProviderGenerate.populate, from the ore pass onwards.  Draw order is
        // load-bearing: every WorldGen below consumes the same chunk Random, so the sequence here
        // must match the Java statement order exactly.
        // =======================================================================================

        // --- ores ------------------------------------------------------------------------------
        auto ore = [&](lce::BlockState block, int count, int veins, int maxY) {
            WorldGenMinable gen(block, count);
            for (int i = 0; i < veins; ++i) {
                c_int x = baseX + rng.nextInt(16);
                c_int y = rng.nextInt(maxY);
                c_int z = baseZ + rng.nextInt(16);
                gen.generate(&world, rng, Pos3D(x, y, z));
            }
        };
        ore(lce::BlocksInit::DIRT.getState(),      32, 20, 128);
        ore(lce::BlocksInit::GRAVEL.getState(),    32, 10, 128);
        ore(lce::BlocksInit::COAL_ORE.getState(),  16, 20, 128);
        ore(lce::BlocksInit::IRON_ORE.getState(),   8, 20,  64);
        ore(lce::BlocksInit::GOLD_ORE.getState(),   8,  2,  32);
        ore(lce::BlocksInit::REDSTONE_ORE.getState(), 7, 8, 16);
        ore(lce::BlocksInit::DIAMOND_ORE.getState(),  7, 1, 16);
        {   // beta: y = nextInt(16) + nextInt(16)  (two draws, not one)
            WorldGenMinable gen(lce::BlocksInit::LAPIS_LAZULI_ORE.getState(), 6);
            c_int x = baseX + rng.nextInt(16);
            c_int y = rng.nextInt(16) + rng.nextInt(16);
            c_int z = baseZ + rng.nextInt(16);
            gen.generate(&world, rng, Pos3D(x, y, z));
        }

        // --- trees -----------------------------------------------------------------------------
        const biome_t biomeId = world.getBiomeIdAt(baseX + 16, baseZ + 16);
        const beta_biomes::def &bdef = beta_biomes::get(biomeId);

        std::array<double, 1> mobNoise{};
        world.getGenerator()->getChunkNoise().mobSpawnerNoise
                .template getRegion<double, 1, 1, 1, 1.0, 1.0, 1.0>(
                        world.getGenerator(),
                        mobNoise, (baseX >> 1), 0, (baseZ >> 1));
        const int var13 = static_cast<int>((mobNoise[0] / 8.0 + rng.nextDouble() * 4.0 + 4.0) / 3.0);
        int treeCount = (rng.nextInt(10) == 0) ? 1 : 0;
        if (bdef.tree_mode == 1)      treeCount += var13 + bdef.tree_const;
        else if (bdef.tree_mode == 2) treeCount -= bdef.tree_const;

        const auto pickTree = [&](biome_t id, RNG &r) -> const WorldGenAbstractTree * {
            switch (id) {
                case beta_forest:
                    if (r.nextInt(5) == 0) return new WorldGenBirchTree(false);
                    if (r.nextInt(3) == 0) return new WorldGenBigTree();
                    return new WorldGenTrees();
                case beta_rainforest:
                    if (r.nextInt(3) == 0) return new WorldGenBigTree();
                    return new WorldGenTrees();
                case beta_taiga:
                    if (r.nextInt(3) == 0) return new WorldGenTaiga1();
                    return new WorldGenTaiga2();
                default:
                    if (r.nextInt(10) == 0) return new WorldGenBigTree();
                    return new WorldGenTrees();
            }
        };

        for (int i = 0; i < treeCount; ++i) {
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int z = baseZ + rng.nextInt(16) + 8;
            const WorldGenAbstractTree *tree = pickTree(biomeId, rng);
            tree->generate(&world, rng, Pos3D(x, world.getHeight(x, z), z));
            delete tree;
        }

        // --- flowers / grass / bushes / reeds / pumpkin / cactus -------------------------------
        for (int i = 0; i < bdef.flowers; ++i) {
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int y = rng.nextInt(128);
            c_int z = baseZ + rng.nextInt(16) + 8;
            WorldGenFlowers(37, BlockFlower::EnumFlowerType::DANDELION).generate(&world, rng, Pos3D(x, y, z));
        }

        for (int i = 0; i < bdef.grass; ++i) {
            BlockTallGrass::EnumType type = BlockTallGrass::EnumType::GRASS;
            if (biomeId == beta_rainforest && rng.nextInt(3) != 0) type = BlockTallGrass::EnumType::FERN;
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int y = rng.nextInt(128);
            c_int z = baseZ + rng.nextInt(16) + 8;
            WorldGenTallGrass(type).generate(&world, rng, Pos3D(x, y, z));
        }

        for (int i = 0; i < bdef.dead_bush; ++i) {
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int y = rng.nextInt(128);
            c_int z = baseZ + rng.nextInt(16) + 8;
            WorldGenDeadBush().generate(&world, rng, Pos3D(x, y, z));
        }

        if (rng.nextInt(2) == 0) {
            c_int x = baseX + rng.nextInt(16) + 8, y = rng.nextInt(128), z = baseZ + rng.nextInt(16) + 8;
            WorldGenFlowers(38, BlockFlower::EnumFlowerType::POPPY).generate(&world, rng, Pos3D(x, y, z));
        }
        if (rng.nextInt(4) == 0) {
            c_int x = baseX + rng.nextInt(16) + 8, y = rng.nextInt(128), z = baseZ + rng.nextInt(16) + 8;
            WorldGenFlowers(lce::BlocksInit::BROWN_MUSHROOM.getState().getID(),
                            BlockFlower::EnumFlowerType::DANDELION).generate(&world, rng, Pos3D(x, y, z));
        }
        if (rng.nextInt(8) == 0) {
            c_int x = baseX + rng.nextInt(16) + 8, y = rng.nextInt(128), z = baseZ + rng.nextInt(16) + 8;
            WorldGenFlowers(lce::BlocksInit::RED_MUSHROOM.getState().getID(),
                            BlockFlower::EnumFlowerType::POPPY).generate(&world, rng, Pos3D(x, y, z));
        }

        for (int i = 0; i < 10; ++i) {
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int y = rng.nextInt(128);
            c_int z = baseZ + rng.nextInt(16) + 8;
            WorldGenReed().generate(&world, rng, Pos3D(x, y, z));
        }

        if (rng.nextInt(32) == 0) {
            c_int x = baseX + rng.nextInt(16) + 8, y = rng.nextInt(128), z = baseZ + rng.nextInt(16) + 8;
            // beta's WorldGenPumpkin: a 3x3 cross of pumpkin blocks on grass.
            for (int dx = -1; dx <= 1; ++dx)
                for (int dz = -1; dz <= 1; ++dz)
                    for (int dy = 0; dy <= 2; ++dy) {
                        const bool body = (dy < 1) || (dx != 0 || dz != 0);
                        if (!body) continue;
                        const Pos3D p(x + dx, y + dy, z + dz);
                        if (world.getBlockId(p) == lce::blocks::AIR_ID &&
                            world.getBlockId(p.down()) == lce::blocks::GRASS_ID) {
                            world.setBlockId(p, lce::BlocksInit::CARVED_PUMPKIN.getState().getID());
                        }
                    }
        }

        for (int i = 0; i < bdef.cacti; ++i) {
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int y = rng.nextInt(128);
            c_int z = baseZ + rng.nextInt(16) + 8;
            WorldGenCactus().generate(&world, rng, Pos3D(x, y, z));
        }

        // --- springs: 50 water, 20 lava --------------------------------------------------------
        for (int i = 0; i < 50; ++i) {
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int y = rng.nextInt(rng.nextInt(120) + 8);
            c_int z = baseZ + rng.nextInt(16) + 8;
            WorldGenLiquids(lce::blocks::FLOWING_WATER_ID).generate(&world, rng, Pos3D(x, y, z));
        }
        for (int i = 0; i < 20; ++i) {
            c_int x = baseX + rng.nextInt(16) + 8;
            c_int y = rng.nextInt(rng.nextInt(rng.nextInt(112) + 8) + 8);
            c_int z = baseZ + rng.nextInt(16) + 8;
            WorldGenLiquids(lce::blocks::FLOWING_LAVA_ID).generate(&world, rng, Pos3D(x, y, z));
        }

        // snow / ice (restored from the block that was commented out)
        c_int xStart = chunkPos.x * 16 + 8;
        c_int zStart = chunkPos.z * 16 + 8;
        for (int xPos = 0; xPos < 16; ++xPos) {
            for (int zPos = 0; zPos < 16; ++zPos) {
                c_int x = xStart + xPos;
                c_int z = zStart + zPos;
                // Skip snow and ice generation if the biome is never cold enough
                if (!world.isSnowyAt(x, z)) continue;

                c_int precipitationHeight = world.getPrecipitationHeight(x, z);
                const auto snowPos = Pos3D(x, precipitationHeight, z);
                const auto waterPos = Pos3D(x, precipitationHeight - 1, z);

                if (world.canBlockFreezeWater(waterPos)) { world.setBlockId(waterPos, lce::blocks::ICE_ID);
                }

                if (world.canSnowAt(snowPos, true)) { // TODO: check light
                    world.setBlockId(snowPos, lce::blocks::SNOW_ID);
                    if (world.getBlockId(snowPos.down()) == lce::blocks::FARMLAND_ID) {
                        world.setBlock(snowPos.down(), lce::BlocksInit::DIRT.getState());
                    }
                }
            }
        }
        // ---------------------------------------------------------------------------------------
        // Optional: reproduce the trailer's hand-dug minecart pit.  The animators placed the cart in
        // a 1x1 shaft cut into the hillside, so the trailer's eye height (y=69.6) is usually INSIDE
        // the terrain at that x/z.  Carving it here (rather than editing chunk data afterwards) keeps
        // every mesh consistent, because this runs before the chunk is meshed.
        //   BATCH_PIT_X / _Z : block column to dig,  BATCH_PIT_EYE : eye y,  BATCH_PIT_FEET : feet y
        // ---------------------------------------------------------------------------------------
        if (const char *px = getenv("BATCH_PIT_X")) {
            // The trailer's minecart sits in a cut the animators dug into the hillside, so the eye
            // height (y=69.6) is normally inside solid rock at that x/z.  Carve a small open chamber
            // so the camera is not embedded in a block: a 5x5 footprint from one block below the feet
            // to one above the eye.  Only the part belonging to THIS chunk is touched, so the cut is
            // still completed when the neighbouring chunks populate.
            const int pxv = std::atoi(px);
            const int pzv = std::atoi(getenv("BATCH_PIT_Z") ? getenv("BATCH_PIT_Z") : "0");
            const int eyeY = std::atoi(getenv("BATCH_PIT_EYE") ? getenv("BATCH_PIT_EYE") : "69");
            const int feetY = std::atoi(getenv("BATCH_PIT_FEET") ? getenv("BATCH_PIT_FEET") : "68");
            constexpr int R = 2;

            const int x0 = std::max(pxv - R, chunkPos.x * 16);
            const int x1 = std::min(pxv + R, chunkPos.x * 16 + 15);
            const int z0 = std::max(pzv - R, chunkPos.z * 16);
            const int z1 = std::min(pzv + R, chunkPos.z * 16 + 15);
            for (int y = feetY - 1; y <= eyeY + 1; ++y) {
                for (int x = x0; x <= x1; ++x) {
                    for (int z = z0; z <= z1; ++z) {
                        chunk->setBlockId(x & 15, y, z & 15, lce::blocks::AIR_ID);
                    }
                }
            }
        }

        chunk->stage = Stage::STAGE_DONE;
        chunk->isModifying.store(false);
    }

}
