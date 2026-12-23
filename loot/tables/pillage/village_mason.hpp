#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: mason.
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
                                 LootItem<1, 1, 1, SMOOTH_STONE.getState()>,
                                 LootItem<1, 1, 1, EMERALD.getState()>
                                 >
                    >::value;
}
