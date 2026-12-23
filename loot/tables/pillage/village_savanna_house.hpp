#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: savanna house.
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
}
