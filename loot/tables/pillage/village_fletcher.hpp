#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: fletcher.
    MU static constexpr auto village_fletcher
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<1, 1, 1, EMERALD.getState()>,
                                 LootItem<2, 1, 3, ARROW.getState()>,
                                 LootItem<6, 1, 3, FEATHER.getState()>,
                                 LootItem<2, 1, 3, EGG.getState()>,
                                 LootItem<6, 1, 3, FLINT.getState()>,
                                 LootItem<6, 1, 3, STICK.getState()>
                                 >
                    >::value;
}
