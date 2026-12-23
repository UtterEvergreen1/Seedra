#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: armorer.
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
}
