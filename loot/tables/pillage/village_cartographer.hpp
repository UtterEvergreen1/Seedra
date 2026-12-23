#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: cartographer.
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
}
