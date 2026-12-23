#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): supply chest of a shipwreck.
    MU static constexpr auto shipwreck_supply
            = LootWrapper<
                    27, false,
                    TableWrapper<3, 10,
                                 LootItem<8, 1, 12, PAPER.getState()>,
                                 LootItem<7, 2, 6, POTATO.getState()>,
                                 LootItem<7, 2, 6, POISONOUS_POTATO.getState()>,
                                 LootItem<7, 4, 8, CARROT.getState()>,
                                 LootItem<7, 8, 21, WHEAT.getState()>,
                                 LootItem<6, 2, 8, COAL.getState()>,
                                 LootItem<5, 5, 24, ROTTEN_FLESH.getState()>,
                                 LootItem<2, 1, 3, BAMBOO.getState()>,
                                 LootItem<2, 1, 3, PUMPKIN.getState()>,
                                 LootItem<3, 1, 5, GUNPOWDER.getState()>,
                                 LootItem<1, 1, 2, TNT.getState()>,
                                 LootItem<3, 1, 1, LEATHER_HELMET.getState(), enchant_random_item>,
                                 LootItem<3, 1, 1, LEATHER_TUNIC.getState(), enchant_random_item>,
                                 LootItem<3, 1, 1, LEATHER_PANTS.getState(), enchant_random_item>,
                                 LootItem<3, 1, 1, LEATHER_BOOTS.getState(), enchant_random_item>
                                 >
                    >::value;
}
