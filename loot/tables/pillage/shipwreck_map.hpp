#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): map chest of a shipwreck.
    MU static constexpr auto shipwreck_map
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 1,
                                 LootItem<1, 1, 1, TREASURE_MAP.getState()>
                                 >,
                    TableWrapper<3, 3,
                                 LootItem< 1, 1, 1, COMPASS.getState()>,
                                 LootItem< 1, 1, 1, EMPTY_MAP.getState()>,
                                 LootItem< 1, 1, 1, CLOCK.getState()>,
                                 LootItem<20, 1, 10, PAPER.getState()>,
                                 LootItem<10, 1, 5, FEATHER.getState()>,
                                 LootItem< 5, 1, 5, BOOK.getState()>
                                 >
                    >::value;
}
