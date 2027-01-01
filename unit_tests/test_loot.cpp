#include "include/doctest.h"

// ── loot primitives ────────────────────────────────────────────────────────
#include "loot/classes/Roll.hpp"
#include "loot/classes/LootItem.hpp"
#include "loot/classes/LootTable.hpp"
#include "loot/classes/Container.hpp"
#include "loot/classes/Buffer.hpp"
#include "loot/classes/LootGenMode.hpp"

// ── full loot tables that contain no enchant functions ─────────────────────
#include "loot/tables/spawn_bonus_chest.hpp"   // no enchant funcs
#include "loot/tables/buried_treasure.hpp"     // no enchant funcs

// ── items for asserting item IDs ───────────────────────────────────────────
#include "lce/items/itemsInit.hpp"
#include "loot/Tables.hpp"

#include <array>
#include <sstream>
#include <string>
#include <vector>

using namespace loot;
using namespace lce::items;

// ============================================================
//  Roll<Min, Max>
// ============================================================
TEST_SUITE("Roll") {

    TEST_CASE("getMin and getMax return template parameters") {
        using R = Roll<2, 8>;
        CHECK(R::getMin() == 2);
        CHECK(R::getMax() == 8);
    }

    TEST_CASE("Roll(1,1) min == max == 1") {
        using R = Roll<1, 1>;
        CHECK(R::getMin() == 1);
        CHECK(R::getMax() == 1);
    }

    TEST_CASE("rollValue stays within [Min, Max]") {
        RNG rng(42ULL);
        for (int i = 0; i < 10000; ++i) {
            const u8 v = Roll<3, 7>::rollValue<false>(rng);
            CHECK(v >= 3);
            CHECK(v <= 7);
        }
    }

    TEST_CASE("rollValue(1,1) always returns 1") {
        RNG rng(0ULL);
        for (int i = 0; i < 100; ++i) {
            CHECK(Roll<1, 1>::rollValue<false>(rng) == 1);
        }
    }

    TEST_CASE("ostream produces non-empty output") {
        Roll<2, 5> r;
        std::ostringstream oss;
        oss << r;
        CHECK_FALSE(oss.str().empty());
    }

    TEST_CASE("ostream output contains min and max values") {
        Roll<3, 9> r;
        std::ostringstream oss;
        oss << r;
        const std::string s = oss.str();
        CHECK(s.find('3') != std::string::npos);
        CHECK(s.find('9') != std::string::npos);
    }
}

// ============================================================
//  LootItem static properties
// ============================================================
TEST_SUITE("LootItem") {

    TEST_CASE("k_Weight reflects template parameter") {
        using Item_t = LootItem<25, 1, 4, IRON_INGOT.getState()>;
        CHECK(Item_t::k_Weight == 25);
    }

    TEST_CASE("k_MinRoll / k_MaxRoll reflect template parameters") {
        using Item_t = LootItem<10, 2, 6, GOLD_INGOT.getState()>;
        CHECK(Item_t::k_MinRoll == 2);
        CHECK(Item_t::k_MaxRoll == 6);
    }

    TEST_CASE("isOnlyOneItem true when MinRoll == MaxRoll == 1") {
        using Item_t = LootItem<5, 1, 1, SADDLE.getState()>;
        CHECK(Item_t::isOnlyOneItem());
    }

    TEST_CASE("isOnlyOneItem false when roll range > 1") {
        using Item_t = LootItem<5, 1, 4, BONE.getState()>;
        CHECK_FALSE(Item_t::isOnlyOneItem());
    }

    TEST_CASE("isAlwaysNItems true when MinRoll == MaxRoll") {
        using Item_t = LootItem<10, 3, 3, COAL.getState()>;
        CHECK(Item_t::isAlwaysNItems());
    }

    TEST_CASE("isAlwaysNItems false when range differs") {
        using Item_t = LootItem<10, 1, 4, COAL.getState()>;
        CHECK_FALSE(Item_t::isAlwaysNItems());
    }

    TEST_CASE("weight() equals k_Weight") {
        using Item_t = LootItem<42, 1, 1, WHEAT.getState()>;
        CHECK(Item_t::weight() == 42u);
    }

    TEST_CASE("generateItemState item count within [Min, Max]") {
        using Item_t = LootItem<10, 2, 8, GUNPOWDER.getState()>;
        constexpr Item_t item{};
        Container<27> container;
        RNG rng(99ULL);
        for (int i = 0; i < 500; ++i) {
            lce::ItemState s = item.generateItemState<27, false>(container, rng);
            CHECK(s.getCount() >= 2);
            CHECK(s.getCount() <= 8);
        }
    }

    TEST_CASE("generateItemState preserves item ID") {
        using Item_t = LootItem<10, 1, 1, DIAMOND.getState()>;
        constexpr Item_t item{};
        Container<27> container;
        RNG rng(7ULL);
        lce::ItemState s = item.generateItemState<27, false>(container, rng);
        CHECK(s.getID() == DIAMOND.getID());
    }
}

// ============================================================
//  TableWrapper / LootTable
// ============================================================
TEST_SUITE("LootTable") {

    // A simple one-item table: Roll(1,1), one item with weight 10.
    using SingleTable = TableWrapper<1, 1, LootItem<10, 1, 1, BREAD.getState()>>;

    TEST_CASE("single-item table: k_Size == 1") {
        CHECK(SingleTable::table_t::k_Size == 1);
    }

    TEST_CASE("single-item table: hasOneItem()") {
        CHECK(SingleTable::value.hasOneItem());
    }

    TEST_CASE("single-item table: totalWeight() == item weight") {
        CHECK(SingleTable::value.totalWeight() == 10u);
    }

    TEST_CASE("single-item table: maxItemCount() == MaxRoll") {
        CHECK(SingleTable::value.maxItemCount() == 1);
    }

    TEST_CASE("single-item table: k_TableType is RETURNS_1") {
        CHECK(SingleTable::table_t::k_TableType == LootTableType::RETURNS_1);
    }

    TEST_CASE("single-item table: rollLootItem always returns BREAD") {
        Container<27> container;
        RNG rng(1ULL);
        for (int i = 0; i < 100; ++i) {
            lce::ItemState s = SingleTable::value.rollLootItem<27, false>(container, rng);
            CHECK(s.getID() == BREAD.getID());
        }
    }

    // A multi-item table: Roll(1,3), two items.
    using MultiTable = TableWrapper<1, 3,
        LootItem<20, 1, 4, IRON_INGOT.getState()>,
        LootItem<10, 1, 2, GOLD_INGOT.getState()>
    >;

    TEST_CASE("multi-item table: k_Size == 2") {
        CHECK(MultiTable::table_t::k_Size == 2);
    }

    TEST_CASE("multi-item table: totalWeight() == sum of weights") {
        CHECK(MultiTable::value.totalWeight() == 30u); // 20 + 10
    }

    TEST_CASE("multi-item table: maxItemCount() == MaxRoll") {
        CHECK(MultiTable::value.maxItemCount() == 3);
    }

    TEST_CASE("multi-item table: k_TableType is RETURNS_R") {
        CHECK(MultiTable::table_t::k_TableType == LootTableType::RETURNS_R);
    }

    TEST_CASE("multi-item table: rollLootItem returns one of the two items") {
        Container<27> container;
        RNG rng(55ULL);
        bool sawIron = false, sawGold = false;
        for (int i = 0; i < 1000; ++i) {
            lce::ItemState s = MultiTable::value.rollLootItem<27, false>(container, rng);
            const u16 id = s.getID();
            CHECK((id == IRON_INGOT.getID() || id == GOLD_INGOT.getID()));
            if (id == IRON_INGOT.getID()) sawIron = true;
            if (id == GOLD_INGOT.getID()) sawGold = true;
        }
        CHECK(sawIron);
        CHECK(sawGold);
    }

    TEST_CASE("fixed-count table: k_TableType is RETURNS_N") {
        using FixedTable = TableWrapper<3, 3, LootItem<10, 1, 4, BONE.getState()>>;
        CHECK(FixedTable::table_t::k_TableType == LootTableType::RETURNS_N);
        CHECK(FixedTable::value.maxItemCount() == 3);
    }

    TEST_CASE("k_MinRoll and k_MaxRoll accessible on table") {
        CHECK(MultiTable::table_t::k_MinRoll == 1);
        CHECK(MultiTable::table_t::k_MaxRoll == 3);
    }

    TEST_CASE("getRollCount stays within [MinRoll, MaxRoll]") {
        RNG rng(123ULL);
        for (int i = 0; i < 1000; ++i) {
            const i32 count = MultiTable::value.getRollCount<false>(rng);
            CHECK(count >= 1);
            CHECK(count <= 3);
        }
    }

    TEST_CASE("LootTableType::setTableType RETURNS_1") {
        CHECK(setTableType<1, 1>() == LootTableType::RETURNS_1);
    }

    TEST_CASE("LootTableType::setTableType RETURNS_N") {
        CHECK(setTableType<3, 3>() == LootTableType::RETURNS_N);
    }

    TEST_CASE("LootTableType::setTableType RETURNS_R") {
        CHECK(setTableType<1, 5>() == LootTableType::RETURNS_R);
    }
}

// ============================================================
//  Container
// ============================================================
TEST_SUITE("Container") {

    TEST_CASE("default constructed container is empty") {
        Container<27> c;
        CHECK(c.slotCount() == 0u);
    }

    TEST_CASE("addItem increases slotCount") {
        Container<27> c;
        lce::ItemState item(BREAD.getID(), 0);
        item.setItemCount(1);
        c.addItem(item);
        CHECK(c.slotCount() == 1u);
    }

    TEST_CASE("addItem stores correct item") {
        Container<27> c;
        lce::ItemState item(DIAMOND.getID(), 0);
        item.setItemCount(3);
        c.addItem(item);
        CHECK(c.getSlotAt(0).getID() == DIAMOND.getID());
        CHECK(c.getSlotAt(0).getCount() == 3);
    }

    TEST_CASE("addItem sets container index sequentially") {
        Container<27> c;
        lce::ItemState a(IRON_INGOT.getID(), 0); a.setItemCount(1);
        lce::ItemState b(GOLD_INGOT.getID(), 0); b.setItemCount(1);
        c.addItem(a);
        c.addItem(b);
        CHECK(c.getSlotAt(0).getContainerIndex() == 0u);
        CHECK(c.getSlotAt(1).getContainerIndex() == 1u);
    }

    TEST_CASE("clear empties the container") {
        Container<27> c;
        lce::ItemState item(COAL.getID(), 0); item.setItemCount(2);
        c.addItem(item);
        c.addItem(item);
        CHECK(c.slotCount() == 2u);
        c.clear();
        CHECK(c.slotCount() == 0u);
    }

    TEST_CASE("setSlot stores item at given index") {
        Container<27> c;
        // manually set size first by adding a placeholder
        lce::ItemState dummy(0, 0); dummy.setItemCount(0);
        for (int i = 0; i < 5; ++i) c.addItem(dummy);

        lce::ItemState item(EMERALD.getID(), 0); item.setItemCount(7);
        c.setSlot<false>(2, item);
        CHECK(c.getSlotAt(2).getID() == EMERALD.getID());
        CHECK(c.getSlotAt(2).getCount() == 7);
    }

    TEST_CASE("enchantCount is 0 on default constructed container") {
        Container<27> c;
        CHECK(c.enchantCount() == 0u);
    }

    TEST_CASE("multiple items can be added up to capacity") {
        Container<27> c;
        lce::ItemState item(STICK.getID(), 0); item.setItemCount(1);
        for (int i = 0; i < 27; ++i) c.addItem(item);
        CHECK(c.slotCount() == 27u);
    }
}

// ============================================================
//  Buffer
// ============================================================
TEST_SUITE("Buffer") {

    TEST_CASE("size() returns 128") {
        CHECK(Buffer::size() == 128u);
    }

    TEST_CASE("itemBuffer() returns non-null pointer") {
        Buffer buf;
        CHECK(buf.itemBuffer() != nullptr);
    }

    TEST_CASE("stackBuffer() returns non-null pointer") {
        Buffer buf;
        CHECK(buf.stackBuffer() != nullptr);
    }

    TEST_CASE("itemBuffer and stackBuffer are distinct pointers") {
        Buffer buf;
        CHECK(buf.itemBuffer() != buf.stackBuffer());
    }

    TEST_CASE("two Buffer instances have independent storage") {
        Buffer a, b;
        CHECK(a.itemBuffer() != b.itemBuffer());
        CHECK(a.stackBuffer() != b.stackBuffer());
    }
}

// ============================================================
//  spawn_bonus_chest (no enchant functions – safe to call directly)
// ============================================================
TEST_SUITE("LootTable_spawn_bonus_chest") {

    TEST_CASE("deterministic: same seed produces same container") {
        constexpr i64 seed = 123456789LL;
        Container<27> c1, c2;
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c1, seed);
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c2, seed);

        REQUIRE(c1.slotCount() == c2.slotCount());
        for (size_t i = 0; i < c1.slotCount(); ++i) {
            CHECK(c1.getSlotAt(static_cast<i32>(i)).getID() ==
                  c2.getSlotAt(static_cast<i32>(i)).getID());
            CHECK(c1.getSlotAt(static_cast<i32>(i)).getCount() ==
                  c2.getSlotAt(static_cast<i32>(i)).getCount());
        }
    }

    TEST_CASE("different seeds produce different results") {
        Container<27> c1, c2;
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c1, 111LL);
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c2, 222LL);

        // At least one item should differ between the two containers
        bool anyDifference = (c1.slotCount() != c2.slotCount());
        if (!anyDifference) {
            for (size_t i = 0; i < c1.slotCount(); ++i) {
                if (c1.getSlotAt(static_cast<i32>(i)).getID() !=
                    c2.getSlotAt(static_cast<i32>(i)).getID() ||
                    c1.getSlotAt(static_cast<i32>(i)).getCount() !=
                    c2.getSlotAt(static_cast<i32>(i)).getCount()) {
                    anyDifference = true;
                    break;
                }
            }
        }
        CHECK(anyDifference);
    }

    TEST_CASE("container is non-empty after generation") {
        Container<27> c;
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, 42LL);
        CHECK(c.slotCount() > 0u);
    }

    TEST_CASE("all generated item counts are >= 1") {
        Container<27> c;
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, 999LL);
        for (size_t i = 0; i < c.slotCount(); ++i) {
            CHECK(c.getSlotAt(static_cast<i32>(i)).getCount() >= 1);
        }
    }

    TEST_CASE("container can be cleared and reused") {
        Container<27> c;
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, 1LL);
        CHECK(c.slotCount() > 0u);
        c.clear();
        CHECK(c.slotCount() == 0u);
        spawn_bonus_chest.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, 1LL);
        CHECK(c.slotCount() > 0u);
    }

    TEST_CASE("getLootFromSeed is deterministic across two identical RNGs") {
        RNG rng1(777ULL), rng2(777ULL);
        Container<27> c1, c2;
        spawn_bonus_chest.getLootFromSeed<GenMode::MOD_NO_SHUF>(c1, rng1);
        spawn_bonus_chest.getLootFromSeed<GenMode::MOD_NO_SHUF>(c2, rng2);

        REQUIRE(c1.slotCount() == c2.slotCount());
        for (size_t i = 0; i < c1.slotCount(); ++i) {
            CHECK(c1.getSlotAt(static_cast<i32>(i)).getID() ==
                  c2.getSlotAt(static_cast<i32>(i)).getID());
        }
    }

    TEST_CASE("getLootFromChunk is deterministic for same world seed + chunk") {
        Container<27> c1, c2;
        spawn_bonus_chest.getLootFromChunk<GenMode::MOD_NO_SHUF>(c1, 100LL, 0, 0);
        spawn_bonus_chest.getLootFromChunk<GenMode::MOD_NO_SHUF>(c2, 100LL, 0, 0);

        REQUIRE(c1.slotCount() == c2.slotCount());
        for (size_t i = 0; i < c1.slotCount(); ++i) {
            CHECK(c1.getSlotAt(static_cast<i32>(i)).getID() ==
                  c2.getSlotAt(static_cast<i32>(i)).getID());
        }
    }

    TEST_CASE("getLootFromChunk differs for different chunk positions") {
        Container<27> c1, c2;
        spawn_bonus_chest.getLootFromChunk<GenMode::MOD_NO_SHUF>(c1, 100LL, 0, 0);
        spawn_bonus_chest.getLootFromChunk<GenMode::MOD_NO_SHUF>(c2, 100LL, 5, 3);

        bool anyDiff = (c1.slotCount() != c2.slotCount());
        if (!anyDiff) {
            for (size_t i = 0; i < c1.slotCount(); ++i) {
                if (c1.getSlotAt(static_cast<i32>(i)).getID() !=
                    c2.getSlotAt(static_cast<i32>(i)).getID()) {
                    anyDiff = true; break;
                }
            }
        }
        CHECK(anyDiff);
    }
}

// ============================================================
//  buried_treasure (aquatic, no enchant functions)
// ============================================================
TEST_SUITE("LootTable_buried_treasure") {

    TEST_CASE("always contains Heart of the Sea (id check)") {
        // The buried_treasure table has a Roll(1,1) table with a single
        // HEART_OF_THE_SEA item, so every generation must include it.
        constexpr u16 heartID = HEART_OF_THE_SEA.getID();
        for (i64 seed = 0; seed < 20; ++seed) {
            Container<27> c;
            buried_treasure.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, seed);
            bool found = false;
            for (size_t i = 0; i < c.slotCount(); ++i) {
                if (c.getSlotAt(static_cast<i32>(i)).getID() == heartID) {
                    found = true;
                    break;
                }
            }
            CHECK(found);
        }
    }

    TEST_CASE("deterministic for same seed") {
        Container<27> c1, c2;
        buried_treasure.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c1, 55LL);
        buried_treasure.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c2, 55LL);

        REQUIRE(c1.slotCount() == c2.slotCount());
        for (size_t i = 0; i < c1.slotCount(); ++i) {
            CHECK(c1.getSlotAt(static_cast<i32>(i)).getID() ==
                  c2.getSlotAt(static_cast<i32>(i)).getID());
        }
    }

    TEST_CASE("correct loot for given seed") {
        Container<27> c1, c2;
        buried_treasure.getLootFromBlock<GenMode::MOD_NO_SHUF>(c1, 5082279377984016605, 344, -295);
        buried_treasure.getLootFromBlock<GenMode::MOD_NO_SHUF>(c2, 5082279377984016605, -360, 105);
        int numCake1 = 0;
        int numCake2 = 0;
        for (size_t i = 0; i < c1.slotCount(); ++i) {
            const auto& slot1 = c1.getSlotAt(static_cast<i32>(i));
            if (slot1.getID() == CAKE.getID()) {
                numCake1 += slot1.getCount();
            }
        }
        for (size_t i = 0; i < c2.slotCount(); ++i) {
            const auto& slot2 = c2.getSlotAt(static_cast<i32>(i));
            if (slot2.getID() == CAKE.getID()) {
                numCake2 += slot2.getCount();
            }
        }
        CHECK(numCake1 == 5);
        CHECK(numCake2 == 5);
    }

    TEST_CASE("slot count is within plausible bounds") {
        // buried_treasure has 2 tables: Roll(1,1) + Roll(5,12). Max items = 13.
        for (i64 seed = 1; seed <= 10; ++seed) {
            Container<27> c;
            buried_treasure.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, seed);
            CHECK(c.slotCount() >= 1u);
            CHECK(c.slotCount() <= 13u);
        }
    }

    TEST_CASE("all item counts are >= 1") {
        Container<27> c;
        buried_treasure.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, 7LL);
        for (size_t i = 0; i < c.slotCount(); ++i) {
            CHECK(c.getSlotAt(static_cast<i32>(i)).getCount() >= 1);
        }
    }
}

TEST_SUITE("Enchants") {
    TEST_CASE("Correct enchants for given loot seed (WIIU aquatic)") {
        enchants::EnchantController::setup(lce::CONSOLE::WIIU, LCEVERSION::AQUATIC);
        Container<27> c;
        stronghold_library.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, 216765366LL);
        CHECK(c.enchantCount() == 11u);
        std::vector<std::string> expectedEnchants = {
                "Loyalty III", "Punch I", "Power IV", "Efficiency IV", "Mending", "Protection IV",
                "Frost Walker II", "Aqua Affinity", "Smite IV", "Curse of Vanishing", "Loyalty III"};
        for (size_t i = 0; i < c.enchantCount(); ++i) { CHECK(c.getEnchantAt(i).toString() == expectedEnchants[i]); }
    }

    TEST_CASE("Correct enchants for given loot seed (PS3 aquatic)") {
        enchants::EnchantController::setup(lce::CONSOLE::PS3, LCEVERSION::ELYTRA);
        Container<27> c;
        stronghold_library.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, 2540137978986425799LL);
        CHECK(c.enchantCount() == 1u);
        std::vector<std::string> expectedEnchants = {"Protection III"};
        for (size_t i = 0; i < c.enchantCount(); ++i) { CHECK(c.getEnchantAt(i).toString() == expectedEnchants[i]); }
    }
}

// ============================================================
//  Chest loot of PS4 1.95 (LCEVERSION::PILLAGE) & table fixes
// ============================================================
TEST_SUITE("Chest loot of PS4 1.95") {

    struct ExpectedSlot { int slot, id, data, count; };

    static void checkChest(const auto &table, const i64 lootSeed, const std::vector<ExpectedSlot> &expected) {
        Container27 chest;
        table.template getLootFromLootTableSeed<GenMode::MODERN>(chest, lootSeed);
        std::array<ExpectedSlot, 27> want{};
        for (const auto &e: expected) want[e.slot] = e;
        CAPTURE(lootSeed);
        for (int i = 0; i < 27; ++i) {
            CAPTURE(i);
            const auto item = chest.getSlotAt(i);
            CHECK(static_cast<int>(item.getCount()) == want[i].count);
            if (want[i].count == 0) continue;
            CHECK(static_cast<int>(item.getID()) == want[i].id);
            CHECK(static_cast<int>(item.getDataTag()) == want[i].data);
        }
    }

    // the expected chests come from running the game's own chest filling code; chests where
    // an enchanted item was rolled are left out
    TEST_CASE("abandoned mineshaft") {
        checkChest(loot::abandoned_mineshaft, 1200, {
                {1, 157, 0, 1}, {3, 66, 0, 1}, {4, 66, 0, 1}, {5, 66, 0, 2}, {8, 66, 0, 2},
                {15, 266, 0, 2}, {16, 265, 0, 1}, {19, 266, 0, 1}, {21, 257, 0, 1}, {22, 157, 0, 1},
                {26, 265, 0, 2}});
        checkChest(loot::abandoned_mineshaft, 1201, {
                {1, 66, 0, 2}, {6, 66, 0, 1}, {8, 50, 0, 2}, {9, 27, 0, 1}, {10, 27, 0, 2},
                {12, 297, 0, 1}, {13, 66, 0, 1}, {15, 362, 0, 1}, {16, 435, 0, 1}, {18, 435, 0, 1},
                {19, 435, 0, 1}, {21, 362, 0, 2}, {22, 50, 0, 3}, {24, 421, 0, 1}, {25, 66, 0, 1}});
    }

    TEST_CASE("desert temple") {
        checkChest(loot::desert_temple, 1300, {
                {0, 352, 0, 4}, {1, 352, 0, 1}, {2, 418, 0, 1}, {3, 12, 0, 2}, {4, 352, 0, 1},
                {6, 287, 0, 1}, {7, 352, 0, 1}, {9, 287, 0, 1}, {10, 352, 0, 3}, {11, 12, 0, 2},
                {15, 287, 0, 1}, {16, 12, 0, 1}, {17, 287, 0, 1}, {18, 287, 0, 1}, {19, 352, 0, 1},
                {20, 287, 0, 1}, {21, 388, 0, 1}, {23, 287, 0, 2}, {24, 287, 0, 1}, {26, 352, 0, 1}});
        checkChest(loot::desert_temple, 1301, {
                {1, 352, 0, 1}, {3, 287, 0, 2}, {4, 287, 0, 1}, {5, 287, 0, 1}, {7, 287, 0, 1},
                {8, 367, 0, 1}, {10, 352, 0, 1}, {11, 12, 0, 1}, {14, 352, 0, 1}, {16, 417, 0, 1},
                {20, 12, 0, 1}, {22, 367, 0, 1}, {24, 367, 0, 3}, {25, 329, 0, 1}});
    }

    TEST_CASE("jungle temple pillage") {
        checkChest(loot::jungle_temple_pillage, 1400, {
                {0, 367, 0, 1}, {2, 265, 0, 2}, {3, 367, 0, 1}, {7, 265, 0, 1}, {11, 265, 0, 1},
                {13, 367, 0, 3}, {15, 367, 0, 1}, {18, 265, 0, 1}, {21, 367, 0, 1}});
        checkChest(loot::jungle_temple_pillage, 1401, {
                {6, 319, 0, 1}, {12, 367, 0, 5}, {15, 319, 0, 1}, {18, 265, 0, 1}, {20, 367, 0, 1},
                {22, 319, 0, 1}});
    }

    TEST_CASE("jungle temple pre-pillage can roll diamonds") {
        enchants::EnchantController::setup(lce::CONSOLE::WIIU, LCEVERSION::AQUATIC);
        bool sawDiamond = false;
        for (i64 seed = 0; seed < 200 && !sawDiamond; ++seed) {
            Container27 c;
            loot::jungle_temple.getLootFromLootTableSeed<GenMode::MOD_NO_SHUF>(c, seed);
            for (size_t i = 0; i < c.slotCount(); ++i) {
                if (c.getSlotAt(static_cast<i32>(i)).getID() == DIAMOND.getID()) {
                    sawDiamond = true;
                    break;
                }
            }
        }
        CHECK(sawDiamond);
    }

    TEST_CASE("pillager outpost") {
        checkChest(loot::pillager_outpost, 1700, {
                {1, 392, 0, 1}, {2, 391, 0, 1}, {3, 262, 0, 3}, {4, 162, 1, 2}, {6, 162, 1, 1},
                {7, 265, 0, 1}, {9, 391, 0, 3}, {10, 262, 0, 1}, {14, 262, 0, 1}, {15, 262, 0, 1},
                {17, 262, 0, 1}, {18, 392, 0, 1}, {21, 391, 0, 1}, {26, 471, 0, 1}});
        checkChest(loot::pillager_outpost, 1701, {
                {1, 287, 0, 2}, {4, 296, 0, 1}, {6, 296, 0, 2}, {7, 296, 0, 1}, {11, 296, 0, 2},
                {12, 471, 0, 1}, {13, 296, 0, 2}, {14, 131, 0, 1}, {15, 296, 0, 1}, {18, 287, 0, 2},
                {20, 162, 1, 1}, {22, 162, 1, 1}, {25, 262, 0, 1}, {26, 262, 0, 3}});
    }

    TEST_CASE("shipwreck map") {
        checkChest(loot::shipwreck_map, 1719, {
                {3, 339, 0, 2}, {9, 339, 0, 1}, {11, 339, 0, 1}, {13, 339, 0, 1}, {15, 339, 0, 1},
                {19, 339, 0, 3}, {23, 339, 0, 1}, {26, 339, 0, 1}});
        checkChest(loot::shipwreck_map, 1741, {
                {4, 339, 0, 3}, {8, 288, 0, 1}, {10, 339, 0, 1}, {11, 339, 0, 2}, {12, 288, 0, 1},
                {13, 339, 0, 3}, {16, 339, 0, 1}, {18, 288, 0, 1}, {20, 339, 0, 6}, {23, 339, 0, 1},
                {24, 288, 0, 1}});
    }

    TEST_CASE("shipwreck supply pillage") {
        checkChest(loot::shipwreck_supply_pillage, 1508, {
                {1, 339, 0, 1}, {8, 392, 0, 2}, {9, 392, 0, 1}, {10, 339, 0, 3}, {12, 391, 0, 1},
                {13, 391, 0, 3}, {14, 339, 0, 9}, {16, 391, 0, 1}, {18, 339, 0, 2}, {19, 391, 0, 1},
                {22, 339, 0, 1}, {23, 296, 0, 19}, {24, 296, 0, 2}, {25, 392, 0, 1}});
        checkChest(loot::shipwreck_supply_pillage, 1510, {
                {1, 392, 0, 1}, {3, 339, 0, 2}, {4, 392, 0, 1}, {5, 391, 0, 1}, {6, 367, 0, 10},
                {7, 339, 0, 5}, {8, 289, 0, 2}, {9, 392, 0, 1}, {10, 339, 0, 1}, {12, 289, 0, 1},
                {13, 391, 0, 5}, {14, 367, 0, 1}, {15, 339, 0, 1}, {16, 391, 0, 1}, {17, 367, 0, 13},
                {19, 367, 0, 3}, {20, 392, 0, 2}, {21, 391, 0, 1}, {23, 391, 0, 3}, {24, 367, 0, 5},
                {25, 367, 0, 1}, {26, 339, 0, 1}});
    }

    TEST_CASE("stronghold library") {
        checkChest(loot::stronghold_library, 1107, {
                {3, 340, 0, 1}, {4, 339, 0, 2}, {9, 340, 0, 1}, {12, 340, 0, 1}, {13, 339, 0, 2},
                {15, 340, 0, 1}, {23, 339, 0, 1}, {26, 340, 0, 1}});
        checkChest(loot::stronghold_library, 1108, {
                {0, 345, 0, 1}, {1, 340, 0, 1}, {2, 339, 0, 1}, {4, 340, 0, 1}, {7, 340, 0, 1},
                {11, 339, 0, 1}, {15, 340, 0, 1}, {19, 340, 0, 2}, {20, 340, 0, 2}, {25, 340, 0, 1},
                {26, 339, 0, 3}});
    }

    TEST_CASE("village armorer") {
        checkChest(loot::village_armorer, 1800, {
                {1, 388, 0, 1}, {2, 265, 0, 1}, {3, 297, 0, 1}, {8, 297, 0, 1}, {17, 297, 0, 2},
                {26, 265, 0, 1}});
        checkChest(loot::village_armorer, 1801, {
                {4, 297, 0, 1}, {5, 265, 0, 1}, {11, 297, 0, 1}, {13, 297, 0, 3}, {14, 297, 0, 1},
                {15, 265, 0, 1}, {18, 297, 0, 2}, {21, 297, 0, 2}, {22, 297, 0, 2}});
    }

    TEST_CASE("village butcher") {
        checkChest(loot::village_butcher, 1900, {
                {2, 319, 0, 1}, {4, 319, 0, 1}, {5, 319, 0, 1}, {7, 319, 0, 1}, {10, 296, 0, 1},
                {15, 296, 0, 2}, {21, 319, 0, 1}, {23, 319, 0, 1}, {25, 423, 0, 1}, {26, 423, 0, 1}});
        checkChest(loot::village_butcher, 1901, {
                {8, 296, 0, 2}, {9, 319, 0, 2}, {11, 296, 0, 1}, {12, 363, 0, 1}, {16, 319, 0, 1},
                {24, 319, 0, 1}, {26, 319, 0, 1}});
    }

    TEST_CASE("village cartographer") {
        checkChest(loot::village_cartographer, 2000, {
                {2, 339, 0, 3}, {3, 395, 0, 1}, {4, 6, 0, 1}, {8, 339, 0, 2}, {11, 395, 0, 1},
                {12, 297, 0, 1}, {17, 297, 0, 1}, {20, 395, 0, 1}, {21, 297, 0, 2}, {23, 395, 0, 2},
                {25, 6, 0, 1}, {26, 395, 0, 1}});
        checkChest(loot::village_cartographer, 2001, {
                {21, 395, 0, 1}, {26, 395, 0, 1}});
    }

    TEST_CASE("village desert house") {
        checkChest(loot::village_desert_house, 2100, {
                {0, 297, 0, 1}, {5, 296, 0, 4}, {16, 81, 0, 1}, {18, 297, 0, 1}, {20, 296, 0, 1},
                {25, 296, 0, 2}});
        checkChest(loot::village_desert_house, 2101, {
                {0, 296, 0, 1}, {3, 296, 0, 3}, {5, 81, 0, 1}, {8, 296, 0, 1}, {9, 296, 0, 1},
                {10, 81, 0, 1}, {11, 297, 0, 1}, {13, 81, 0, 1}, {14, 296, 0, 1}, {15, 296, 0, 1},
                {19, 81, 0, 1}, {20, 81, 0, 1}, {21, 296, 0, 1}, {22, 32, 0, 1}, {25, 296, 0, 1}});
    }

    TEST_CASE("village fletcher") {
        checkChest(loot::village_fletcher, 2200, {
                {4, 318, 0, 1}, {5, 280, 0, 1}, {8, 280, 0, 1}, {21, 344, 0, 1}, {24, 288, 0, 1},
                {26, 288, 0, 1}});
        checkChest(loot::village_fletcher, 2201, {
                {0, 280, 0, 1}, {3, 318, 0, 1}, {6, 280, 0, 1}, {8, 280, 0, 1}, {11, 318, 0, 2},
                {12, 280, 0, 1}, {20, 280, 0, 1}, {22, 280, 0, 1}, {24, 288, 0, 1}});
    }

    TEST_CASE("village mason") {
        checkChest(loot::village_mason, 2300, {
                {0, 322, 0, 1}, {8, 297, 0, 2}, {10, 297, 0, 1}, {12, 1, 0, 1}, {19, 388, 0, 1},
                {25, 297, 0, 1}});
        checkChest(loot::village_mason, 2301, {
                {12, 297, 0, 2}, {16, 388, 0, 1}, {18, 297, 0, 2}, {20, 390, 0, 1}, {22, 390, 0, 1},
                {23, 388, 0, 1}});
    }

    TEST_CASE("village plains house") {
        checkChest(loot::village_plains_house, 2400, {
                {1, 388, 0, 1}, {3, 297, 0, 1}, {4, 297, 0, 2}, {8, 392, 0, 1}, {9, 388, 0, 2},
                {12, 392, 0, 2}, {13, 37, 0, 1}, {20, 297, 0, 1}, {22, 288, 0, 1}, {23, 392, 0, 3}});
        checkChest(loot::village_plains_house, 2401, {
                {3, 260, 0, 1}, {9, 260, 0, 1}, {10, 392, 0, 1}, {13, 260, 0, 1}, {14, 37, 0, 1},
                {15, 392, 0, 1}, {17, 260, 0, 1}});
    }

    TEST_CASE("village savanna house") {
        checkChest(loot::village_savanna_house, 2500, {
                {1, 295, 0, 2}, {3, 6, 4, 1}, {14, 295, 0, 3}, {17, 6, 4, 1}, {23, 297, 0, 1}});
        checkChest(loot::village_savanna_house, 2501, {
                {0, 297, 0, 1}, {1, 295, 0, 1}, {3, 295, 0, 1}, {6, 6, 4, 1}, {9, 6, 4, 1},
                {11, 6, 4, 1}, {14, 6, 4, 1}, {18, 175, 2, 1}, {19, 295, 0, 1}, {22, 297, 0, 1},
                {23, 297, 0, 1}, {24, 6, 4, 1}, {26, 297, 0, 1}});
    }

    TEST_CASE("village shepherd") {
        checkChest(loot::village_shepherd, 2600, {
                {0, 35, 0, 1}, {4, 35, 0, 1}, {11, 388, 0, 1}, {16, 35, 0, 2}, {17, 35, 0, 1},
                {18, 35, 0, 1}});
        checkChest(loot::village_shepherd, 2601, {
                {8, 35, 15, 1}, {13, 35, 0, 1}, {14, 35, 8, 2}, {16, 35, 8, 1}});
    }

    TEST_CASE("village snowy house") {
        checkChest(loot::village_snowy_house, 2700, {
                {5, 78, 0, 1}, {6, 263, 0, 1}, {11, 297, 0, 1}, {13, 332, 0, 1}, {15, 297, 0, 2},
                {16, 435, 0, 4}, {22, 273, 0, 1}, {24, 435, 0, 1}, {26, 332, 0, 1}});
        checkChest(loot::village_snowy_house, 2701, {
                {0, 332, 0, 3}, {2, 435, 0, 1}, {4, 392, 0, 1}, {5, 392, 0, 4}, {9, 435, 0, 4},
                {14, 332, 0, 2}, {17, 263, 0, 1}, {22, 263, 0, 1}});
    }

    TEST_CASE("village taiga house") {
        checkChest(loot::village_taiga_house, 2800, {
                {0, 392, 0, 1}, {1, 297, 0, 1}, {2, 297, 0, 1}, {3, 400, 0, 1}, {4, 297, 0, 1},
                {9, 17, 1, 1}, {12, 297, 0, 1}, {13, 31, 2, 1}, {15, 392, 0, 2}, {16, 17, 1, 2},
                {17, 175, 3, 1}, {23, 297, 0, 1}, {24, 297, 0, 1}});
        checkChest(loot::village_taiga_house, 2801, {
                {0, 392, 0, 1}, {1, 17, 1, 1}, {3, 452, 0, 1}, {8, 17, 1, 1}, {17, 17, 1, 1},
                {20, 17, 1, 1}, {21, 452, 0, 2}, {26, 392, 0, 1}});
    }

    TEST_CASE("village tannery") {
        checkChest(loot::village_tannery, 2900, {
                {3, 334, 0, 1}, {15, 301, 0, 1}, {20, 297, 0, 1}, {25, 297, 0, 1}, {26, 297, 0, 1}});
        checkChest(loot::village_tannery, 2901, {
                {1, 297, 0, 1}, {11, 297, 0, 2}, {13, 388, 0, 1}, {14, 388, 0, 1}, {21, 297, 0, 1},
                {23, 300, 0, 1}, {24, 297, 0, 1}});
    }

    TEST_CASE("village temple") {
        checkChest(loot::village_temple, 3000, {
                {1, 297, 0, 1}, {2, 331, 0, 1}, {3, 367, 0, 1}, {9, 297, 0, 3}, {10, 367, 0, 1},
                {11, 367, 0, 1}, {13, 367, 0, 1}, {15, 331, 0, 1}, {16, 367, 0, 1}});
        checkChest(loot::village_temple, 3001, {
                {1, 367, 0, 1}, {4, 297, 0, 1}, {8, 297, 0, 2}, {9, 388, 0, 1}, {16, 351, 4, 1},
                {18, 351, 4, 1}, {21, 351, 4, 3}, {23, 297, 0, 1}, {25, 297, 0, 1}, {26, 367, 0, 1}});
    }

    TEST_CASE("village toolsmith") {
        checkChest(loot::village_toolsmith, 3100, {
                {2, 256, 0, 1}, {4, 297, 0, 1}, {8, 280, 0, 1}, {9, 280, 0, 1}, {10, 280, 0, 1},
                {15, 297, 0, 1}, {18, 297, 0, 1}, {25, 280, 0, 1}});
        checkChest(loot::village_toolsmith, 3101, {
                {1, 280, 0, 1}, {2, 265, 0, 1}, {3, 280, 0, 1}, {4, 265, 0, 1}, {6, 280, 0, 1},
                {10, 297, 0, 1}, {17, 297, 0, 1}, {18, 265, 0, 1}, {22, 280, 0, 1}, {25, 257, 0, 1},
                {26, 265, 0, 2}});
    }

    TEST_CASE("village weaponsmith") {
        CHECK(&loot::village_weaponsmith == &loot::blacksmith);
        checkChest(loot::village_weaponsmith, 3200, {
                {0, 297, 0, 1}, {2, 265, 0, 1}, {5, 264, 0, 1}, {7, 260, 0, 1}, {8, 264, 0, 1},
                {10, 307, 0, 1}, {17, 265, 0, 1}, {19, 265, 0, 1}, {24, 260, 0, 1}});
        checkChest(loot::village_weaponsmith, 3201, {
                {4, 260, 0, 1}, {5, 260, 0, 1}, {8, 260, 0, 1}, {9, 266, 0, 1}, {13, 49, 0, 4},
                {14, 49, 0, 1}});
    }

    TEST_CASE("woodland mansion") {
        checkChest(loot::woodland_mansion, 1601, {
                {2, 287, 0, 3}, {7, 263, 0, 1}, {8, 352, 0, 2}, {12, 367, 0, 1}, {13, 287, 0, 1},
                {14, 2256, 0, 1}, {15, 421, 0, 1}, {17, 263, 0, 1}, {19, 263, 0, 1}, {22, 352, 0, 1},
                {23, 352, 0, 1}, {26, 352, 0, 2}});
        checkChest(loot::woodland_mansion, 1603, {
                {0, 263, 0, 1}, {2, 289, 0, 1}, {3, 263, 0, 1}, {5, 289, 0, 2}, {7, 2257, 0, 1},
                {9, 367, 0, 1}, {11, 263, 0, 1}, {12, 289, 0, 1}, {13, 289, 0, 1}, {17, 296, 0, 1},
                {20, 296, 0, 1}, {22, 367, 0, 2}, {25, 367, 0, 1}, {26, 367, 0, 3}});
    }
}
