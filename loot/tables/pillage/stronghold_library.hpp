#pragma once

#include "loot/classes/Loot.hpp"
#include "loot/tables/pillage/items.hpp"

namespace loot::pillage {

    using namespace lce::items;

    /// Chest loot of LCEVERSION::PILLAGE (PS4 1.95): stronghold library.
    MU static constexpr auto stronghold_library
            = LootWrapper<
                    27, false,
                    TableWrapper<2, 10,
                                 LootItem<100, 1, 3, BOOK.getState()>,
                                 LootItem<100, 2, 7, PAPER.getState()>,
                                 LootItem<  5, 1, 1, EMPTY_MAP.getState()>,
                                 LootItem<  5, 1, 1, COMPASS.getState()>,
                                 LootItem< 60, 1, 1, ENCHANTED_BOOK.getState(), enchant_levels_book_30>
                                 >
                    >::value;
}
