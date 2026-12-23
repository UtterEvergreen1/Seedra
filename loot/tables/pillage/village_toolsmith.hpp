#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: toolsmith.
    MU static constexpr auto village_toolsmith
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 3, DIAMOND.getState()>,
                                 LootItem< 5, 1, 5, IRON_INGOT.getState()>,
                                 LootItem< 1, 1, 3, GOLD_INGOT.getState()>,
                                 LootItem<15, 1, 3, BREAD.getState()>,
                                 LootItem< 5, 1, 1, IRON_PICKAXE.getState()>,
                                 LootItem< 1, 1, 3, COAL.getState()>,
                                 LootItem<20, 1, 3, STICK.getState()>,
                                 LootItem< 5, 1, 1, IRON_SHOVEL.getState()>
                                 >
                    >::value;
}
