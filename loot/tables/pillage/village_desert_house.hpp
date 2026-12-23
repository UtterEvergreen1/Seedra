#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: desert house.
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
}
