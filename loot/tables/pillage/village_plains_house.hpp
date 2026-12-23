#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: plains house.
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
}
