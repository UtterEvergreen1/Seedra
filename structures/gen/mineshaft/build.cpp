#include "mineshaft.hpp"

#include "components/StructureComponent.hpp"

#include "terrain/ChunkPrimer.hpp"
#include "terrain/World.hpp"

#include "lce/blocks/__include.hpp"
#include "structures/gen/FeaturePiece.hpp"

namespace build::mineshaft {

    // declarations


    MU ND extern lce::BlockState getBiomeSpecificPlank(c_int structureType);
    MU ND extern lce::BlockState getBiomeSpecificFence(c_int structureType);

    extern bool func_189918_a(World& world, const BoundingBox& chunkBB, c_int minX, c_int maxX,
                              c_int y, c_int z, const StructureComponent& piece);

    static void Corridor_func_189921_a(World& world, const BoundingBox& chunkBB,
                                       c_int minX, c_int minY, c_int minZ, c_int maxY, c_int maxX,
                                       RNG& rng, const StructureComponent& piece);

    static void Corridor_placeCobwebsRandomly(World& world, const BoundingBox& chunkBB, RNG& rng,
                                              c_float chance, c_int x, c_int y, c_int z, const StructureComponent& piece);

    void Crossing_placePlankPillar(World& world, const BoundingBox& chunkBB, c_int x, c_int minY,
                                   c_int z, c_int maxY, const StructureComponent& piece);


    // definitions


    using namespace lce::blocks;
    using namespace lce::blocks::states;


    /**
     * @brief Gets biome-specific plank block state for the mineshaft.
     *
     * @param structureType The type of the structure.
     * @return The block state of the biome-specific plank.
     */
    lce::BlockState getBiomeSpecificPlank(const StructureVariant variant) {
        switch (variant) {
            case StructureVariant::SV_Mineshaft_Normal:
            default:
                return lce::BlocksInit::OAK_WOOD_PLANK.getState();
            case StructureVariant::SV_Mineshaft_Mesa:
                return lce::BlocksInit::DARK_OAK_WOOD_PLANK.getState();
        }
    }

    /**
     * @brief Gets biome-specific fence block state for the mineshaft.
     *
     * @param structureType The type of the structure.
     * @return The block state of the biome-specific fence.
     */
    lce::BlockState getBiomeSpecificFence(const StructureVariant variant) {
        switch (variant) {
            case StructureVariant::SV_Mineshaft_Normal:
            default:
                return lce::BlocksInit::OAK_FENCE.getState();
            case StructureVariant::SV_Mineshaft_Mesa:
                return lce::BlocksInit::DARK_OAK_FENCE.getState();
        }
    }

    /**
     * @brief Performs a specific operation on the world and bounding box.
     *
     * @param world The world to modify.
     * @param chunkBB The bounding box of the chunk.
     * @param minX The minimum X coordinate.
     * @param maxX The maximum X coordinate.
     * @param y The Y coordinate.
     * @param z The Z coordinate.
     * @param piece The structure component.
     * @return True if the operation was successful, false otherwise.
     */
    bool func_189918_a(World& world, const BoundingBox& chunkBB, c_int minX, c_int maxX, c_int y,
                       c_int z, const StructureComponent& piece) {
        for (int x = minX; x <= maxX; ++x) {
            if (isReplaceableBlock(
                        piece.getBlockStateFromPos(world, x, y + 1, z, chunkBB).getID())) {
                return false;
            }
        }

        return true;
    }

    FeaturePiece(Room);
    FeaturePiece(Corridor);
    FeaturePiece(Crossing);
    FeaturePiece(Stairs);

    bool Corridor::addComponentParts(World& worldIn, RNG& rng, const BoundingBox& chunkBB, StructureComponent& piece) {
        if (piece.isLiquidInStructureBoundingBox(worldIn, chunkBB)) { return false; }

        c_bool hasRails = piece.m_data & 1;
        c_bool hasSpiders = piece.m_data >> 1 & 1;
        bool spawnerPlaced = false;
        int sectionCount;
        if (getAxis(piece.m_facing) == EnumAxis::Z) {
            sectionCount = piece.getZSize() / 5;
        } else {
            sectionCount = piece.getXSize() / 5;
        }

        c_int i1 = sectionCount * 5 - 1;

        constexpr lce::BlockState air = lce::BlocksInit::AIR.getState();

        const lce::BlockState iblockstate = getBiomeSpecificPlank(piece.variant);
        piece.fillWithAir(worldIn, chunkBB, 0, 0, 0, 2, 1, i1);
        piece.fillWithBlocksRandomLightCheck(worldIn, chunkBB, rng, 0.8F, 0, 2, 0, 2, 2, i1, air, air, false, 0);

        if (hasSpiders) {
            piece.fillWithBlocksRandomLightCheck(worldIn, chunkBB, rng, 0.6F, 0, 0, 0, 2, 1, i1, air, air, false, 8);
        }

        for (int j1 = 0; j1 < sectionCount; ++j1) {
            c_int k1 = 2 + j1 * 5;
            Corridor_func_189921_a(worldIn, chunkBB, 0, 0, k1, 2, 2, rng, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.1F, 0, 2, k1 - 1, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.1F, 2, 2, k1 - 1, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.1F, 0, 2, k1 + 1, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.1F, 2, 2, k1 + 1, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.05F, 0, 2, k1 - 2, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.05F, 2, 2, k1 - 2, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.05F, 0, 2, k1 + 2, piece);
            Corridor_placeCobwebsRandomly(worldIn, chunkBB, rng, 0.05F, 2, 2, k1 + 2, piece);

            if (rng.nextInt(100) == 0) {
                // generateChest(worldIn, chunkBB, rng, 2, 0, k1 - 1, LootTableList.CHESTS_ABANDONED_MINESHAFT);
                piece.setBlockState(worldIn, chunkBB, 2, 0, k1 - 1, lce::BlocksInit::CHEST.getState());
                rng.nextLong();
            }


            if (rng.nextInt(100) == 0) {
                // generateChest(worldIn, chunkBB, rng, 0, 0, k1 + 1, LootTableList.CHESTS_ABANDONED_MINESHAFT);
                piece.setBlockState(worldIn, chunkBB, 0, 0, k1 + 1, lce::BlocksInit::CHEST.getState());
                rng.nextLong();
            }

            if (hasSpiders && !spawnerPlaced) {
                c_int i2 = k1 - 1 + rng.nextInt(3);
                const Pos3D blockPos = piece.getWorldXYZ(1, 0, i2); // (j2, l1, k2);

                if (chunkBB.isVecInside(blockPos) && piece.getLightLevelAtBlock(worldIn, 1, 0, i2, chunkBB) < 8) {
                    spawnerPlaced = true;
                    // caveSpider
                    piece.setBlockState(worldIn, chunkBB, 1, 0, 1, lce::BlocksInit::MONSTER_SPAWNER.getState());
                }
            }
        }

        for (int l2 = 0; l2 <= 2; ++l2) {
            for (int i3 = 0; i3 <= i1; ++i3) {
                MU int k3 = -1;
                const lce::BlockState iBlockState3 =
                        piece.getBlockStateFromPos(worldIn, l2, -1, i3, chunkBB);

                if (isReplaceableBlock(iBlockState3.getID()) &&
                    piece.getLightLevelAtBlock(worldIn, l2, -1, i3, chunkBB) < 8) {
                    MU int l3 = -1;
                    piece.setBlockState(worldIn, chunkBB, l2, -1, i3, iblockstate);
                }
            }
        }

        if (hasRails) {
            c_auto iblockstate1 = lce::BlocksInit::RAIL.getStateFromMeta(states::Rail::withProperty(states::RailShape::NS));

            for (int j3 = 0; j3 <= i1; ++j3) {
                const lce::BlockState iBlockState2 = piece.getBlockStateFromPos(worldIn, 1, -1, j3, chunkBB);
                if (!isReplaceableBlock(iBlockState2.getID()) && isFullBlock(iBlockState2.getID())) {
                    c_float f = piece.getLightLevelAtBlock(worldIn, 1, 0, j3, chunkBB) > 8 ? 0.9F : 0.7F;
                    piece.randomlyPlaceBlock(worldIn, chunkBB, rng, f, 1, 0, j3, iblockstate1);
                }
            }
        }

        return true;
    }



    /**
     * @brief Performs a specific operation on the corridor.
     *
     * @param world The world to modify.
     * @param chunkBB The bounding box of the chunk.
     * @param minX The minimum X coordinate.
     * @param minY The minimum Y coordinate.
     * @param minZ The minimum Z coordinate.
     * @param maxY The maximum Y coordinate.
     * @param maxX The maximum X coordinate.
     * @param rng The random number generator.
     * @param piece The structure component.
     */
    void Corridor_func_189921_a(World& world, const BoundingBox& chunkBB,
                                 c_int minX, c_int minY, c_int minZ, c_int maxY, c_int maxX, RNG& rng,
                                 const StructureComponent& piece) {

        if (func_189918_a(world, chunkBB, minX, maxX, maxY, minZ, piece)) {
            const lce::BlockState plank = getBiomeSpecificPlank(piece.variant);
            const lce::BlockState fence = getBiomeSpecificFence(piece.variant);
            constexpr lce::BlockState air = lce::BlocksInit::AIR.getState();

            piece.fillWithBlocks(world, chunkBB, minX, minY, minZ, minX, maxY - 1, minZ, fence, air, false);
            piece.fillWithBlocks(world, chunkBB, maxX, minY, minZ, maxX, maxY - 1, minZ, fence, air, false);

            if (rng.nextInt(4) == 0) {
                piece.fillWithBlocks(world, chunkBB, minX, maxY, minZ, minX, maxY, minZ, plank, air, false);
                piece.fillWithBlocks(world, chunkBB, maxX, maxY, minZ, maxX, maxY, minZ, plank, air, false);
            } else {
                piece.fillWithBlocks(world, chunkBB, minX, maxY, minZ, maxX, maxY, minZ, plank, air, false);
                const lce::BlockState torchNorth = lce::BlocksInit::TORCH.getStateFromMeta(
                        states::Torch::withProperty(EnumFacing::NORTH));
                piece.randomlyPlaceBlock(world, chunkBB, rng, 0.05F, minX + 1, maxY, minZ - 1, torchNorth);
                const lce::BlockState torchSouth = lce::BlocksInit::TORCH.getStateFromMeta(
                        states::Torch::withProperty(EnumFacing::SOUTH));
                piece.randomlyPlaceBlock(world, chunkBB, rng, 0.05F, minX + 1, maxY, minZ + 1, torchSouth);
            }
        }
    }

    /**
     * @brief Places cobwebs randomly in the corridor.
     *
     * @param world The world to modify.
     * @param chunkBB The bounding box of the chunk.
     * @param rng The random number generator.
     * @param chance The chance of placing a cobweb.
     * @param x The X coordinate.
     * @param y The Y coordinate.
     * @param z The Z coordinate.
     * @param piece The structure component.
     */
    void Corridor_placeCobwebsRandomly(World& world, const BoundingBox& chunkBB, RNG& rng, c_float chance,
                                        c_int x, c_int y, c_int z, const StructureComponent& piece) {
        if (piece.getLightLevelAtBlock(world, x, y, z, chunkBB) < 8) {
            piece.randomlyPlaceBlock(world, chunkBB, rng, chance, x, y, z, lce::BlocksInit::COBWEB.getState());
        }
    }

    bool Room::addComponentParts(World& worldIn, MU RNG& rng, const BoundingBox& chunkBB, StructureComponent& piece) {
        if (piece.isLiquidInStructureBoundingBox(worldIn, chunkBB)) { return false; }


        piece.fillWithBlocks(worldIn, chunkBB, 0, 0, 0, piece.m_maxX - piece.m_minX, 0, piece.m_maxZ - piece.m_minZ,
                             lce::BlocksInit::DIRT.getState(), lce::BlocksInit::AIR.getState(), false);
        piece.fillWithAir(worldIn, chunkBB, 0, 1, 0, piece.m_maxX - piece.m_minX,
                          std::min(3, piece.m_maxY - piece.m_minY), piece.m_maxZ - piece.m_minZ);

        // for (const BoundingBox& sbb: roomsLinkedToTheRoom) {
        //     piece.fillWithBlocks(worldIn, chunkBB, sbb.piece.minX, sbb.piece.maxY - 2,
        //                    sbb.piece.minZ, sbb.piece.maxX, sbb.piece.maxY,
        //                    sbb.piece.maxZ, air, air, false);
        // }

        piece.randomlyRareFillWithBlocks(worldIn, chunkBB, 0, 4, 0, piece.m_maxX - piece.m_minX,
                                         piece.m_maxY - piece.m_minY, piece.m_maxZ - piece.m_minZ, lce::BlocksInit::AIR.getState(), false);
        return true;
    }


    bool Crossing::addComponentParts(World& worldIn, MU RNG& rng, const BoundingBox& chunkBB, StructureComponent& piece) {
        if (piece.isLiquidInStructureBoundingBox(worldIn, chunkBB)) { return false; }

        const bool isMultipleFloors = piece.m_data & 1;

        const lce::BlockState iblockstate = getBiomeSpecificPlank(piece.variant);

        if (isMultipleFloors) {
            piece.fillWithAir(worldIn, chunkBB, 1, 0, 0, piece.m_maxX - piece.m_minX - 1, 3 - 1,
                              piece.m_maxZ - piece.m_minZ);
            piece.fillWithAir(worldIn, chunkBB, 0, 0, 1, piece.m_maxX - piece.m_minX, 3 - 1,
                              piece.m_maxZ - piece.m_minZ - 1);
            piece.fillWithAir(worldIn, chunkBB, 1, piece.m_maxY - piece.m_minY - 2, 0,
                              piece.m_maxX - piece.m_minX - 1, piece.m_maxY - piece.m_minY,
                              piece.m_maxZ - piece.m_minZ);
            piece.fillWithAir(worldIn, chunkBB, 0, piece.m_maxY - piece.m_minY - 2, 1,
                              piece.m_maxX - piece.m_minX, piece.m_maxY - piece.m_minY,
                              piece.m_maxZ - piece.m_minZ - 1);
            piece.fillWithAir(worldIn, chunkBB, 1, 3, 1, piece.m_maxX - piece.m_minX - 1, 3,
                              piece.m_maxZ - piece.m_minZ - 1);
        } else {
            piece.fillWithAir(worldIn, chunkBB, 1, 0, 0, piece.m_maxX - piece.m_minX - 1, piece.m_maxY - piece.m_minY,
                              piece.m_maxZ - piece.m_minZ);
            piece.fillWithAir(worldIn, chunkBB, 0, 0, 1, piece.m_maxX - piece.m_minX, piece.m_maxY - piece.m_minY,
                              piece.m_maxZ - piece.m_minZ - 1);
        }

        Crossing_placePlankPillar(worldIn, chunkBB, 1, 0, 1, piece.m_maxY - piece.m_minY, piece);
        Crossing_placePlankPillar(worldIn, chunkBB, 1, 0, piece.m_maxZ - piece.m_minZ - 1, piece.m_maxY - piece.m_minY, piece);
        Crossing_placePlankPillar(worldIn, chunkBB, piece.m_maxX - piece.m_minX - 1, 0, 1, piece.m_maxY - piece.m_minY, piece);
        Crossing_placePlankPillar(worldIn, chunkBB, piece.m_maxX - piece.m_minX - 1, 0, piece.m_maxZ - piece.m_minZ - 1,
                         piece.m_maxY - piece.m_minY, piece);

        for (int i = 0; i <= piece.m_maxX - piece.m_minX; ++i) {
            for (int j = 0; j <= piece.m_maxZ - piece.m_minZ; ++j) {
                if (isReplaceableBlock(
                            piece.getBlockStateFromPos(worldIn, i, -1, j, chunkBB).getID()) &&
                    piece.getLightLevelAtBlock(worldIn, i, -1, j, chunkBB) < 8) {
                    piece.setBlockState(worldIn, chunkBB, i, -1, j, iblockstate);
                }
            }
        }

        return true;
    }


    void Crossing_placePlankPillar(World& world, const BoundingBox& chunkBB, c_int x, c_int minY,
                                    c_int z, c_int maxY, const StructureComponent& piece) {

        c_auto block = piece.getBlockStateFromPos(world, x, maxY + 1, z, chunkBB);

        if (!isReplaceableBlock(block.getID())) {
            const lce::BlockState plank = getBiomeSpecificPlank(piece.variant);
            piece.fillWithBlocks(world, chunkBB, x, minY, z, x, maxY, z, plank, lce::BlocksInit::AIR.getState(), false);
        }
    }


    bool Stairs::addComponentParts(World& worldIn, MU RNG& rng, const BoundingBox& chunkBB, StructureComponent& piece) {
        if (piece.isLiquidInStructureBoundingBox(worldIn, chunkBB)) { return false; }

        piece.fillWithAir(worldIn, chunkBB, 0, 5, 0, 2, 7, 1);
        piece.fillWithAir(worldIn, chunkBB, 0, 0, 7, 2, 2, 8);
        for (int i = 0; i < 5; ++i) {
            piece.fillWithAir(worldIn, chunkBB, 0, 5 - i - (i < 4 ? 1 : 0), 2 + i, 2, 7 - i, 2 + i);
        }

        return true;
    }


    /**
     * @brief Adds component parts to the world.
     *
     * @param worldIn The world to modify.
     * @param rng The random number generator.
     * @param chunkBB The bounding box of the chunk.
     * @param piece The structure component.
     * @return True if the parts were added successfully, false otherwise.
     */
    bool addComponentParts(World& worldIn, RNG& rng, const BoundingBox& chunkBB, StructureComponent& piece) {
        bool result = false;

        switch (piece.m_type) {
            case PT_Mineshaft_Crossing:
                result = Crossing::addComponentParts(worldIn, rng, chunkBB, piece);
                break;
            case PT_Mineshaft_Room:
                result = Room::addComponentParts(worldIn, rng, chunkBB, piece);
                break;
            case PT_Mineshaft_Corridor:
                result = Corridor::addComponentParts(worldIn, rng, chunkBB, piece);
                break;
            case PT_Mineshaft_Stairs:
                result = Stairs::addComponentParts(worldIn, rng, chunkBB, piece);
                break;
            default:;
        }
        return result;
    }
}



