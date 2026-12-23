#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: temple.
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
}
