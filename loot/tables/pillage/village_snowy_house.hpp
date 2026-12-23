#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): village: snowy house.
    MU static constexpr auto village_snowy_house
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 8,
                                 LootItem< 1, 1, 1, BLUE_ICE.getState()>,
                                 LootItem< 4, 1, 1, SNOW.getState()>,
                                 LootItem<10, 1, 7, POTATO.getState()>,
                                 LootItem<10, 1, 4, BREAD.getState()>,
                                 LootItem<10, 1, 5, BEETROOT_SEEDS.getState()>,
                                 LootItem< 1, 1, 1, BEETROOT_SOUP.getState()>,
                                 LootItem< 1, 1, 1, FURNACE.getState()>,
                                 LootItem< 1, 1, 4, EMERALD.getState()>,
                                 LootItem<10, 1, 7, SNOWBALL.getState()>,
                                 LootItem< 5, 1, 4, COAL.getState()>
                                 >
                    >::value;
}
