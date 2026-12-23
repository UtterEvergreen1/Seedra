#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: shepherd.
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
}
