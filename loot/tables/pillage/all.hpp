#pragma once

#include "loot/tables/pillage/abandoned_mineshaft.hpp"
#include "loot/tables/pillage/desert_temple.hpp"
#include "loot/tables/pillage/jungle_temple.hpp"
#include "loot/tables/pillage/pillager_outpost.hpp"
#include "loot/tables/pillage/shipwreck_map.hpp"
#include "loot/tables/pillage/shipwreck_supply.hpp"
#include "loot/tables/pillage/stronghold_library.hpp"
#include "loot/tables/pillage/village_armorer.hpp"
#include "loot/tables/pillage/village_butcher.hpp"
#include "loot/tables/pillage/village_cartographer.hpp"
#include "loot/tables/pillage/village_desert_house.hpp"
#include "loot/tables/pillage/village_fletcher.hpp"
#include "loot/tables/pillage/village_mason.hpp"
#include "loot/tables/pillage/village_plains_house.hpp"
#include "loot/tables/pillage/village_savanna_house.hpp"
#include "loot/tables/pillage/village_shepherd.hpp"
#include "loot/tables/pillage/village_snowy_house.hpp"
#include "loot/tables/pillage/village_taiga_house.hpp"
#include "loot/tables/pillage/village_tannery.hpp"
#include "loot/tables/pillage/village_temple.hpp"
#include "loot/tables/pillage/village_toolsmith.hpp"
#include "loot/tables/pillage/village_weaponsmith.hpp"
#include "loot/tables/pillage/woodland_mansion.hpp"

// tables that are the same in PS4 1.95
#include "loot/tables/blacksmith.hpp"
#include "loot/tables/buried_treasure.hpp"
#include "loot/tables/end_city_treasure.hpp"
#include "loot/tables/igloo.hpp"
#include "loot/tables/jungle_temple_dispenser.hpp"
#include "loot/tables/nether_bridge.hpp"
#include "loot/tables/shipwreck_treasure.hpp"
#include "loot/tables/simple_dungeon.hpp"
#include "loot/tables/spawn_bonus_chest.hpp"
#include "loot/tables/stronghold_crossing.hpp"
#include "loot/tables/underwater_ruin_big.hpp"
#include "loot/tables/underwater_ruin_small.hpp"
#include "loot/tables/village_two_room_house.hpp"
#include "loot/tables/stronghold_corridor_aquatic.hpp"

namespace loot::pillage {
    using loot::blacksmith;
    using loot::buried_treasure;
    using loot::end_city_treasure;
    using loot::igloo;
    using loot::jungle_temple_dispenser;
    using loot::nether_bridge;
    using loot::shipwreck_treasure;
    using loot::simple_dungeon;
    using loot::spawn_bonus_chest;
    using loot::stronghold_crossing;
    using loot::underwater_ruin_big;
    using loot::underwater_ruin_small;
    using loot::village_two_room_house;
    MU static constexpr const auto& stronghold_corridor = loot::stronghold_corridor_aquatic;
}
