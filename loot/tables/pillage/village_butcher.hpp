#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: butcher.
    MU static constexpr auto village_butcher
            = LootWrapper<
                    27, false,
                    TableWrapper<1, 5,
                                 LootItem<1, 1, 1, EMERALD.getState()>,
                                 LootItem<6, 1, 3, RAW_PORKCHOP.getState()>,
                                 LootItem<6, 1, 3, WHEAT.getState()>,
                                 LootItem<6, 1, 3, RAW_BEEF.getState()>,
                                 LootItem<6, 1, 3, RAW_MUTTON.getState()>,
                                 LootItem<3, 1, 3, COAL.getState()>
                                 >
                    >::value;
}
