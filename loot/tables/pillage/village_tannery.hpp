#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: tannery.
    MU static constexpr auto village_tannery
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<1, 1, 3, LEATHER.getState()>,
                                 LootItem<2, 1, 1, LEATHER_TUNIC.getState()>,
                                 LootItem<2, 1, 1, LEATHER_BOOTS.getState()>,
                                 LootItem<2, 1, 1, LEATHER_HELMET.getState()>,
                                 LootItem<5, 1, 4, BREAD.getState()>,
                                 LootItem<2, 1, 1, LEATHER_PANTS.getState()>,
                                 LootItem<1, 1, 1, SADDLE.getState()>,
                                 LootItem<1, 1, 4, EMERALD.getState()>
                                 >
                    >::value;
}
