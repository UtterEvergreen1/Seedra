#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: taiga house.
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
                                 LootItem< 1, 1, 1, DARK_OAK_SIGN.getStateFromMeta(1)>,
                                 LootItem<10, 1, 5, SPRUCE_WOOD.getState()>
                                 >
                    >::value;
}
