#pragma once

#include "lce/items/itemsInit.hpp"
#include "loot/classes/Loot.hpp"
#include "loot/tables/blacksmith.hpp"
#include "loot/tables/pillage_items.hpp"

namespace loot {

    using namespace lce::items;

    /// Village & Pillage (PS4 1.95 / LCEVERSION::PILLAGE) village chest loot tables.

    MU static constexpr auto village_armorer
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<2, 1, 3, IRON_INGOT.getState()>,
                                 LootItem<4, 1, 4, BREAD.getState()>,
                                 LootItem<1, 1, 1, IRON_HELMET.getState()>,
                                 LootItem<1, 1, 1, EMERALD.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_butcher
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<1, 1, 1, EMERALD.getState()>,
                                 LootItem<6, 1, 3, RAW_PORKCHOP.getState()>,
                                 LootItem<6, 1, 3, WHEAT.getState()>,
                                 LootItem<6, 1, 3, RAW_BEEF.getState()>,
                                 LootItem<6, 1, 3, RAW_MUTTON.getState()>,
                                 LootItem<3, 1, 3, COAL.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_cartographer
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<10, 1, 3, EMPTY_MAP.getState()>,
                                 LootItem<15, 1, 5, PAPER.getState()>,
                                 LootItem< 5, 1, 1, COMPASS.getState()>,
                                 LootItem<15, 1, 4, BREAD.getState()>,
                                 LootItem< 5, 1, 2, OAK_SAPLING.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_desert_house
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 1, CLAY.getState()>,
                                 LootItem< 1, 1, 1, CACTUS_GREEN.getState()>,
                                 LootItem<10, 1, 4, CACTUS.getState()>,
                                 LootItem<10, 1, 7, WHEAT.getState()>,
                                 LootItem<10, 1, 4, BREAD.getState()>,
                                 LootItem< 1, 1, 1, BOOK.getState()>,
                                 LootItem< 2, 1, 3, DEAD_BUSH.getState()>,
                                 LootItem< 1, 1, 3, EMERALD.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_fletcher
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<1, 1, 1, EMERALD.getState()>,
                                 LootItem<2, 1, 3, ARROW.getState()>,
                                 LootItem<6, 1, 3, FEATHER.getState()>,
                                 LootItem<2, 1, 3, EGG.getState()>,
                                 LootItem<6, 1, 3, FLINT.getState()>,
                                 LootItem<6, 1, 3, STICK.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_mason
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<1, 1, 3, CLAY.getState()>,
                                 LootItem<1, 1, 1, FLOWER_POT.getState()>,
                                 LootItem<2, 1, 1, STONE.getState()>,
                                 LootItem<2, 1, 1, STONE_BRICKS.getState()>,
                                 LootItem<4, 1, 4, BREAD.getState()>,
                                 LootItem<1, 1, 1, DANDELION_YELLOW.getState()>,
                                 LootItem<1, 1, 1, pillage_items::SMOOTH_STONE.getState()>,
                                 LootItem<1, 1, 1, EMERALD.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_plains_house
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 3, GOLD_NUGGET.getState()>,
                                 LootItem< 2, 1, 1, DANDELION.getState()>,
                                 LootItem< 1, 1, 1, POPPY.getState()>,
                                 LootItem<10, 1, 7, POTATO.getState()>,
                                 LootItem<10, 1, 4, BREAD.getState()>,
                                 LootItem<10, 1, 5, APPLE.getState()>,
                                 LootItem< 1, 1, 1, BOOK.getState()>,
                                 LootItem< 1, 1, 1, FEATHER.getState()>,
                                 LootItem< 2, 1, 4, EMERALD.getState()>,
                                 LootItem< 5, 1, 2, OAK_SAPLING.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_savanna_house
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 3, GOLD_NUGGET.getState()>,
                                 LootItem< 5, 1, 1, TALL_GRASS_GRASS.getState()>,
                                 LootItem< 5, 1, 1, DOUBLE_TALLGRASS.getState()>,
                                 LootItem<10, 1, 4, BREAD.getState()>,
                                 LootItem<10, 1, 5, WHEAT_SEEDS.getState()>,
                                 LootItem< 2, 1, 4, EMERALD.getState()>,
                                 LootItem<10, 1, 2, ACACIA_SAPLING.getState()>,
                                 LootItem< 1, 1, 1, SADDLE.getState()>,
                                 LootItem< 1, 1, 2, TORCH.getState()>,
                                 LootItem< 1, 1, 1, BUCKET.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_shepherd
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<6, 1, 8, WHITE_WOOL.getState()>,
                                 LootItem<3, 1, 3, BLACK_WOOL.getState()>,
                                 LootItem<2, 1, 3, GRAY_WOOL.getState()>,
                                 LootItem<2, 1, 3, BROWN_WOOL.getState()>,
                                 LootItem<2, 1, 3, LIGHT_GRAY_WOOL.getState()>,
                                 LootItem<1, 1, 1, EMERALD.getState()>,
                                 LootItem<1, 1, 1, SHEARS.getState()>,
                                 LootItem<6, 1, 6, WHEAT.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_snowy_house
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 1, pillage_items::BLUE_ICE.getState()>,
                                 LootItem< 4, 1, 1, SNOW.getState()>,
                                 LootItem<10, 1, 7, POTATO.getState()>,
                                 LootItem<10, 1, 4, BREAD.getState()>,
                                 LootItem<10, 1, 5, BEETROOT_SEEDS.getState()>,
                                 LootItem< 1, 1, 1, BEETROOT_SOUP.getState()>,
                                 LootItem< 1, 1, 1, FURNACE.getState()>,
                                 LootItem< 1, 1, 4, EMERALD.getState()>,
                                 LootItem<10, 1, 7, SNOWBALL.getState()>,
                                 LootItem< 5, 1, 4, COAL.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_taiga_house
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 5, IRON_NUGGET.getState()>,
                                 LootItem< 2, 1, 1, TALL_GRASS_FERN.getState()>,
                                 LootItem< 2, 1, 1, LARGE_FERN.getState()>,
                                 LootItem<10, 1, 7, POTATO.getState()>,
                                 LootItem<10, 1, 4, BREAD.getState()>,
                                 LootItem< 5, 1, 5, PUMPKIN_SEEDS.getState()>,
                                 LootItem< 1, 1, 1, PUMPKIN_PIE.getState()>,
                                 LootItem< 2, 1, 4, EMERALD.getState()>,
                                 LootItem< 5, 1, 5, SPRUCE_SAPLING.getState()>,
                                 LootItem< 1, 1, 1, pillage_items::DARK_OAK_SIGN.getStateFromMeta(1)>,
                                 LootItem<10, 1, 5, SPRUCE_WOOD.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_tannery
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<1, 1, 3, LEATHER.getState()>,
                                 LootItem<2, 1, 1, LEATHER_TUNIC.getState()>,
                                 LootItem<2, 1, 1, LEATHER_BOOTS.getState()>,
                                 LootItem<2, 1, 1, LEATHER_HELMET.getState()>,
                                 LootItem<5, 1, 4, BREAD.getState()>,
                                 LootItem<2, 1, 1, LEATHER_PANTS.getState()>,
                                 LootItem<1, 1, 1, SADDLE.getState()>,
                                 LootItem<1, 1, 4, EMERALD.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_temple
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem<2, 1, 4, REDSTONE.getState()>,
                                 LootItem<7, 1, 4, BREAD.getState()>,
                                 LootItem<7, 1, 4, ROTTEN_FLESH.getState()>,
                                 LootItem<1, 1, 4, LAPIS_LAZULI.getState()>,
                                 LootItem<1, 1, 4, GOLD_INGOT.getState()>,
                                 LootItem<1, 1, 4, EMERALD.getState()>
                                 >
                    >::value;

    MU static constexpr auto village_toolsmith
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 3, DIAMOND.getState()>,
                                 LootItem< 5, 1, 5, IRON_INGOT.getState()>,
                                 LootItem< 1, 1, 3, GOLD_INGOT.getState()>,
                                 LootItem<15, 1, 3, BREAD.getState()>,
                                 LootItem< 5, 1, 1, IRON_PICKAXE.getState()>,
                                 LootItem< 1, 1, 3, COAL.getState()>,
                                 LootItem<20, 1, 3, STICK.getState()>,
                                 LootItem< 5, 1, 1, IRON_SHOVEL.getState()>
                                 >
                    >::value;

    /// Identical to pre-1.14 village blacksmith loot table.
    MU static constexpr const auto &village_weaponsmith = blacksmith;
}
