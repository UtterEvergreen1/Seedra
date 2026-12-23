#pragma once

#include "lce/items/itemsInit.hpp"

/// Items of PS4 1.95 that lce does not have yet. The ids are the ones the game registers.
namespace loot::pillage {
    MU static constexpr auto BAMBOO = lce::Item(319, 0, "Bamboo", "minecraft:bamboo");
    MU static constexpr auto CROSSBOW = lce::Item(471, 0, "Crossbow", "minecraft:crossbow");
    MU static constexpr auto BLUE_ICE = lce::Item(273, 0, "Blue Ice", "minecraft:blue_ice");
    MU static constexpr auto SMOOTH_STONE = lce::Item(322, 0, "Smooth Stone", "minecraft:smooth_stone");
    MU static constexpr auto DARK_OAK_SIGN = lce::Item(470, 0, "Dark Oak Sign", "minecraft:dark_oak_sign");
}
