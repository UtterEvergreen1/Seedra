#pragma once

#include "lce/items/itemsInit.hpp"
#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage_items.hpp"

namespace loot {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): pillager outpost.
    MU static constexpr auto pillager_outpost
            = LootWrapper<
                    27, false,
                    TableWrapper<0, 1,
                                 LootItem<1, 1, 1, pillage_items::CROSSBOW.getState()>
                                 >,
                    TableWrapper<2, 3,
                                 LootItem<7, 3, 5, WHEAT.getState()>,
                                 LootItem<5, 2, 5, POTATO.getState()>,
                                 LootItem<5, 3, 5, CARROT.getState()>
                                 >,
                    TableWrapper<1, 3,
                                 LootItem<1, 2, 3, DARK_OAK_WOOD.getState()>
                                 >,
                    TableWrapper<2, 3,
                                 LootItem<7, 1, 1, BOTTLE_O_ENCHANTING.getState()>,
                                 LootItem<4, 1, 6, STRING.getState()>,
                                 LootItem<4, 2, 7, ARROW.getState()>,
                                 LootItem<3, 1, 3, TRIPWIRE_HOOK.getState()>,
                                 LootItem<3, 1, 3, IRON_INGOT.getState()>,
                                 LootItem<1, 1, 1, ENCHANTED_BOOK.getState(), enchant_random_book>
                                 >
                    >::value;
}
