#include "PillageCarver.hpp"

#include <algorithm>
#include <cmath>

#include "common/MathHelper.hpp"
#include "common/constants.hpp"
#include "lce/blocks/__include.hpp"
#include "terrain/biomes/biome.hpp"
#include "terrain/biomes/layers.hpp"
#include "terrain/generator.hpp"

using namespace lce::blocks;

namespace {
    constexpr int LAVA_LEVEL = 11;
    constexpr int UNDERWATER_LAVA_LEVEL = 9;
    constexpr int SEA_LEVEL_TOP = 62;
    constexpr int MAX_HEIGHT = 120;

    int floorInt(c_double value) { return static_cast<int>(std::floor(value)); }

    // the underwater carvers use real sine and cosine, not the table
    float realSin(c_float value) { return static_cast<float>(std::sin(static_cast<double>(value))); }
    float realCos(c_float value) { return static_cast<float>(std::cos(static_cast<double>(value))); }

    bool isWater(c_u16 block) { return block == FLOWING_WATER_ID || block == STILL_WATER_ID; }
}


void PillageCarver::carve(ChunkPrimer* chunk, const Pos2D chunkPos) {
    m_chunk = chunk;
    m_chunkPos = chunkPos;
    m_oceans.clear();

    forEachStart(true, [this](RNG& rng, const Pos2D start) { addUnderwaterCaves(rng, start); });
    forEachStart(true, [this](RNG& rng, const Pos2D start) { addUnderwaterRavine(rng, start); });
    forEachStart(false, [this](RNG& rng, const Pos2D start) { addCaves(rng, start); });
    forEachStart(false, [this](RNG& rng, const Pos2D start) { addRavine(rng, start); });
}


void PillageCarver::forEachStart(c_bool underwater, const std::function<void(RNG&, Pos2D)>& feature) {
    c_auto worldSeed = static_cast<u64>(m_g->getWorldSeed());
    RNG rng;
    rng.setSeed(worldSeed);

    u64 multiplierX, multiplierZ;
    if (underwater) { // odd 32-bit numbers, but the products are 64-bit
        multiplierX = static_cast<u64>(static_cast<i64>(rng.nextInt() / 2 * 2 + 1));
        multiplierZ = static_cast<u64>(static_cast<i64>(rng.nextInt() / 2 * 2 + 1));
    } else {
        multiplierX = static_cast<u64>(rng.nextLongI());
        multiplierZ = static_cast<u64>(rng.nextLongI());
    }

    for (int x = m_chunkPos.x - CHUNK_RANGE; x <= m_chunkPos.x + CHUNK_RANGE; ++x) {
        for (int z = m_chunkPos.z - CHUNK_RANGE; z <= m_chunkPos.z + CHUNK_RANGE; ++z) {
            c_u64 seedX = static_cast<u64>(static_cast<i64>(x)) * multiplierX;
            c_u64 seedZ = static_cast<u64>(static_cast<i64>(z)) * multiplierZ;
            rng.setSeed((underwater ? seedX + seedZ : seedX ^ seedZ) ^ worldSeed);
            feature(rng, {x, z});
        }
    }
}


bool PillageCarver::isOceanAt(c_double x, c_double z) {
    const std::pair<int, int> pos(floorInt(x), floorInt(z));
    c_auto it = m_oceans.find(pos);
    if (it != m_oceans.end()) return it->second;
    c_bool ocean = isOceanic(m_g->getBiomeIdAt(1, pos.first, pos.second));
    m_oceans.emplace(pos, ocean);
    return ocean;
}


bool PillageCarver::isNear(c_double x, c_double z, c_double width) const {
    c_double centerX = m_chunkPos.x * 16 + 8;
    c_double centerZ = m_chunkPos.z * 16 + 8;
    return x >= centerX - 16.0 - width * 2.0 && x <= centerX + 16.0 + width * 2.0 &&
           z >= centerZ - 16.0 - width * 2.0 && z <= centerZ + 16.0 + width * 2.0;
}


PillageCarver::Box PillageCarver::getBox(const DoublePos3D& pos, c_double width, c_double height) const {
    c_int chunkX = m_chunkPos.x * 16;
    c_int chunkZ = m_chunkPos.z * 16;
    return {std::max(0, floorInt(pos.x - width) - chunkX - 1), std::min(16, floorInt(pos.x + width) - chunkX + 1),
            std::max(1, floorInt(pos.y - height) - 1),         std::min(MAX_HEIGHT, floorInt(pos.y + height) + 1),
            std::max(0, floorInt(pos.z - width) - chunkZ - 1), std::min(16, floorInt(pos.z + width) - chunkZ + 1)};
}


PillageCarver::RavineShape PillageCarver::makeRavineShape(RNG& rng) {
    RavineShape shape{};
    float scale = 1.0F;
    for (size_t y = 0; y < shape.size(); ++y) {
        if (y == 0 || rng.nextInt(3) == 0) {
            c_float a = rng.nextFloat();
            c_float b = rng.nextFloat();
            scale = b * a + 1.0F;
        }
        shape[y] = scale * scale;
    }
    return shape;
}


// ---------------------------------------------------------------------------------------------------------------------
//  caves and ravines
// ---------------------------------------------------------------------------------------------------------------------


void PillageCarver::addCaves(RNG& rng, const Pos2D start) {
    int count = rng.nextInt(40);
    count = rng.nextInt(count + 1);
    count = rng.nextInt(count + 1);
    if (rng.nextInt(15) != 0) return;

    for (int i = 0; i < count; ++i) {
        DoublePos3D pos;
        pos.x = start.x * 16 + rng.nextInt(16);
        c_int maxY = rng.nextInt(120) + 8;
        pos.y = rng.nextInt(maxY);
        pos.z = start.z * 16 + rng.nextInt(16);

        int tunnels = 1;
        if (rng.nextInt(4) == 0) {
            c_i64 seed = rng.nextLongI();
            c_float width = 1.0F + rng.nextFloat() * 6.0F;
            carveCave({seed, pos, width, 0.0F, 0.0F, -1, 0, 0.5});
            tunnels += rng.nextInt(4);
        }

        for (int j = 0; j < tunnels; ++j) {
            c_float yaw = rng.nextFloat() * (PI_FLOAT * 2.0F);
            c_float pitch = (rng.nextFloat() - 0.5F) * 2.0F / 8.0F;
            float width = rng.nextFloat() * 2.0F;
            width += rng.nextFloat();
            if (rng.nextInt(10) == 0) {
                c_float a = rng.nextFloat();
                c_float b = rng.nextFloat();
                width *= a * b * 3.0F + 1.0F;
            }
            c_i64 seed = rng.nextLongI();
            carveCave({seed, pos, width, yaw, pitch, 0, 0, 1.0});
        }
    }
}


void PillageCarver::carveCave(Tunnel t) {
    RNG rng;
    rng.setSeed(static_cast<u64>(t.seed));
    const DoublePos3D start = t.pos;
    c_double centerX = m_chunkPos.x * 16 + 8;
    c_double centerZ = m_chunkPos.z * 16 + 8;

    if (t.maxSegment <= 0) t.maxSegment = 112 - rng.nextInt(28);
    c_bool isRoom = t.segment == -1;
    if (isRoom) t.segment = t.maxSegment / 2;
    c_int splitSegment = rng.nextInt(t.maxSegment / 2) + t.maxSegment / 4;
    c_float pitchScale = rng.nextInt(6) == 0 ? 0.92F : 0.7F;

    float yawChange = 0.0F;
    float pitchChange = 0.0F;

    for (int i = t.segment; i < t.maxSegment; ++i) {
        c_double width = 1.5 + static_cast<double>(MathHelper::sin(static_cast<float>(i) * PI_FLOAT /
                                                                   static_cast<float>(t.maxSegment)) * t.width);
        c_double height = width * t.heightScale;
        c_float cosPitch = MathHelper::cos(t.pitch);
        t.pos.x += static_cast<double>(MathHelper::cos(t.yaw) * cosPitch);
        t.pos.y += static_cast<double>(MathHelper::sin(t.pitch));
        t.pos.z += static_cast<double>(MathHelper::sin(t.yaw) * cosPitch);

        c_float p1 = rng.nextFloat(), p2 = rng.nextFloat(), p3 = rng.nextFloat();
        c_float y1 = rng.nextFloat(), y2 = rng.nextFloat(), y3 = rng.nextFloat();
        t.pitch = t.pitch * pitchScale + pitchChange * 0.1F;
        pitchChange = pitchChange * 0.9F + (p1 - p2) * p3 * 2.0F;
        t.yaw += yawChange * 0.1F;
        yawChange = yawChange * 0.75F + (y1 - y2) * y3 * 4.0F;

        if (!isRoom && i == splitSegment && t.width > 1.0F) {
            for (c_float side : {-HALF_PI_FLOAT, HALF_PI_FLOAT}) {
                c_i64 seed = rng.nextLongI();
                c_float branchWidth = rng.nextFloat() * 0.5F + 0.5F;
                carveCave({seed, t.pos, branchWidth, t.yaw + side, t.pitch / 3.0F, i, t.maxSegment, 1.0});
            }
            return;
        }
        if (!isRoom && rng.nextInt(4) == 0) continue;

        c_double dx = t.pos.x - centerX;
        c_double dz = t.pos.z - centerZ;
        c_double left = t.maxSegment - i;
        c_double limit = t.width + 18.0F;
        if (dx * dx + dz * dz - left * left > limit * limit) return;
        if (!isNear(t.pos.x, t.pos.z, width)) continue;

        if (isTouchingWater(getBox(t.pos, width, height))) continue;
        if (isOceanAt(start.x, start.z)) return; // the whole tunnel ends here, so it never gets to its branches
        carveSegment(t.pos, width, height, nullptr);
        if (isRoom) return;
    }
}


void PillageCarver::addRavine(RNG& rng, const Pos2D start) {
    if (rng.nextInt(50) != 0) return;

    DoublePos3D pos;
    pos.x = start.x * 16 + rng.nextInt(16);
    c_int maxY = rng.nextInt(40) + 8;
    pos.y = rng.nextInt(maxY) + 20;
    pos.z = start.z * 16 + rng.nextInt(16);
    c_float yaw = rng.nextFloat() * (PI_FLOAT * 2.0F);
    c_float pitch = (rng.nextFloat() - 0.5F) * 2.0F / 8.0F;
    float width = rng.nextFloat() * 2.0F;
    width = (width + rng.nextFloat()) * 2.0F;
    c_i64 seed = rng.nextLongI();
    carveRavine({seed, pos, width, yaw, pitch, 0, 0, 3.0});
}


void PillageCarver::carveRavine(Tunnel t) {
    RNG rng;
    rng.setSeed(static_cast<u64>(t.seed));
    const DoublePos3D start = t.pos;
    c_double centerX = m_chunkPos.x * 16 + 8;
    c_double centerZ = m_chunkPos.z * 16 + 8;
    c_int maxSegment = 112 - rng.nextInt(28);
    const RavineShape shape = makeRavineShape(rng);

    float yawChange = 0.0F;
    float pitchChange = 0.0F;

    for (int i = 0; i < maxSegment; ++i) {
        double width = 1.5 + static_cast<double>(MathHelper::sin(static_cast<float>(i) * PI_FLOAT /
                                                                 static_cast<float>(maxSegment)) * t.width);
        double height = width * t.heightScale;
        width *= static_cast<double>(rng.nextFloat()) * 0.25 + 0.75;
        height *= static_cast<double>(rng.nextFloat()) * 0.25 + 0.75;
        c_float cosPitch = MathHelper::cos(t.pitch);
        t.pos.x += static_cast<double>(MathHelper::cos(t.yaw) * cosPitch);
        t.pos.y += static_cast<double>(MathHelper::sin(t.pitch));
        t.pos.z += static_cast<double>(MathHelper::sin(t.yaw) * cosPitch);

        c_float p1 = rng.nextFloat(), p2 = rng.nextFloat(), p3 = rng.nextFloat();
        c_float y1 = rng.nextFloat(), y2 = rng.nextFloat(), y3 = rng.nextFloat();
        t.pitch = t.pitch * 0.7F + pitchChange * 0.05F;
        pitchChange = pitchChange * 0.8F + (p1 - p2) * p3 * 2.0F;
        t.yaw += yawChange * 0.05F;
        yawChange = yawChange * 0.5F + (y1 - y2) * y3 * 4.0F;
        if (rng.nextInt(4) == 0) continue;

        c_double dx = t.pos.x - centerX;
        c_double dz = t.pos.z - centerZ;
        c_double left = maxSegment - i;
        c_double limit = t.width + 18.0F;
        if (dx * dx + dz * dz - left * left > limit * limit) return;
        if (!isNear(t.pos.x, t.pos.z, width)) continue;

        if (isTouchingWater(getBox(t.pos, width, height))) continue;
        if (isOceanAt(start.x, start.z)) return;
        carveSegment(t.pos, width, height, &shape);
    }
}


bool PillageCarver::isTouchingWater(const Box& box) const {
    for (int x = box.x0; x < box.x1; ++x) {
        for (int z = box.z0; z < box.z1; ++z) {
            c_bool isEdge = x == box.x0 || x == box.x1 - 1 || z == box.z0 || z == box.z1 - 1;
            for (int y = box.y1 + 1; y >= box.y0 - 1; --y) {
                if (isWater(m_chunk->getBlockId(x, y, z))) return true;
                if (!isEdge && y > box.y0) y = box.y0; // inside only the top and the bottom are checked
            }
        }
    }
    return false;
}


void PillageCarver::carveSegment(const DoublePos3D& pos, c_double width, c_double height, const RavineShape* shape) {
    const Box box = getBox(pos, width, height);
    bool isOceanChecked = shape != nullptr; // only caves look at the biome of the segment
    for (int x = box.x0; x < box.x1; ++x) {
        c_double dx = (static_cast<double>(x + m_chunkPos.x * 16) + 0.5 - pos.x) / width;
        for (int z = box.z0; z < box.z1; ++z) {
            c_double dz = (static_cast<double>(z + m_chunkPos.z * 16) + 0.5 - pos.z) / width;
            c_double distance = dx * dx + dz * dz;
            if (distance >= 1.0) continue;

            bool isTopBlock = false;
            for (int y = box.y1 - 1; y >= box.y0; --y) {
                if (shape != nullptr) {
                    c_double dy = (static_cast<double>(y) + 0.5 - pos.y) / height;
                    if (distance * static_cast<double>((*shape)[y]) + dy * dy / 6.0 >= 1.0) continue;
                } else { // caves are one block higher
                    c_double dy = (static_cast<double>(y - 1) + 0.5 - pos.y) / height;
                    if (dy <= -0.7 || distance + dy * dy >= 1.0) continue;
                }

                c_u16 block = m_chunk->getBlockId(x, y, z);
                if (block == GRASS_ID || block == MYCELIUM_ID) isTopBlock = true;
                if (!canReplaceBlock(block, m_chunk->getBlockId(x, y + 1, z))) continue;
                if (!isOceanChecked) {
                    isOceanChecked = true;
                    if (isOceanAt(pos.x, pos.z)) return;
                }
                removeBlock(x, y, z, isTopBlock);
            }
        }
    }
}


void PillageCarver::removeBlock(c_int x, c_int y, c_int z, c_bool isTopBlock) {
    if (y < LAVA_LEVEL) {
        m_chunk->setBlockId(x, y, z, STILL_LAVA_ID);
        return;
    }
    m_chunk->setBlockId(x, y, z, AIR_ID);
    if (isTopBlock && m_chunk->getBlockId(x, y - 1, z) == DIRT_ID) {
        const Biome* biome = m_g->getBiomeAt(1, m_chunkPos.x * 16 + x, m_chunkPos.z * 16 + z);
        m_chunk->setBlockId(x, y - 1, z, biome->m_topBlock.getID());
    }
}


bool PillageCarver::canReplaceBlock(c_u16 block, c_u16 blockAbove) {
    switch (block) {
        case STONE_ID:
        case GRASS_ID:
        case DIRT_ID:
        case SANDSTONE_ID:
        case SNOW_ID:
        case MYCELIUM_ID:
        case STAINED_HARDENED_CLAY_ID:
        case HARDENED_CLAY_ID:
        case RED_SANDSTONE_ID:
            return true;
        case SAND_ID:
        case GRAVEL_ID:
            return !isWater(blockAbove);
        default:
            return false;
    }
}


// ---------------------------------------------------------------------------------------------------------------------
//  underwater caves and ravines
// ---------------------------------------------------------------------------------------------------------------------


void PillageCarver::addUnderwaterCaves(RNG& rng, const Pos2D start) {
    int count = rng.nextInt(40);
    count = rng.nextInt(count + 1);
    count = rng.nextInt(count + 1);
    if (rng.nextInt(15) != 0) return;

    for (int i = 0; i < count; ++i) {
        DoublePos3D pos; // other order than the normal caves
        pos.z = start.z * 16 + rng.nextInt(16);
        c_int maxY = rng.nextInt(120) + 8;
        pos.y = rng.nextInt(maxY);
        pos.x = start.x * 16 + rng.nextInt(16);

        int tunnels = 1;
        if (rng.nextInt(4) == 0) {
            c_i64 seed = rng.nextLongI();
            c_float width = rng.nextFloat() * 6.0F + 1.0F;
            carveUnderwaterCave({seed, pos, width, 0.0F, 0.0F, -1, 0, 0.5});
            tunnels += rng.nextInt(4);
        }

        for (int j = 0; j < tunnels; ++j) {
            float yaw = rng.nextFloat() * PI_FLOAT;
            yaw += yaw;
            float pitch = rng.nextFloat() - 0.5F;
            pitch = (pitch + pitch) * 0.125F;
            float width = rng.nextFloat();
            width += width;
            width = rng.nextFloat() + width;
            c_i64 seed = rng.nextLongI();
            carveUnderwaterCave({seed, pos, width, yaw, pitch, 0, 0, 1.0});
        }
    }
}


void PillageCarver::carveUnderwaterCave(Tunnel t) {
    RNG rng;
    rng.setSeed(static_cast<u64>(t.seed));
    const DoublePos3D start = t.pos;

    if (t.maxSegment < 1) t.maxSegment = 112 - rng.nextInt(28);
    c_bool isRoom = t.segment == -1;
    if (isRoom) t.segment = t.maxSegment / 2;
    c_int splitSegment = rng.nextInt(t.maxSegment / 2) + t.maxSegment / 4;
    c_float pitchScale = rng.nextInt(6) == 0 ? 0.92F : 0.7F;
    c_float centerX = static_cast<float>(m_chunkPos.x * 16 + 8);
    c_float centerZ = static_cast<float>(m_chunkPos.z * 16 + 8);

    float yawChange = 0.0F;
    float pitchChange = 0.0F;

    for (int i = t.segment; i < t.maxSegment; ++i) {
        c_float width = realSin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(t.maxSegment)) * t.width + 1.5F;
        c_float height = width * static_cast<float>(t.heightScale);
        c_float cosPitch = realCos(t.pitch);
        t.pos.x += static_cast<double>(cosPitch * realCos(t.yaw));
        t.pos.y += static_cast<double>(realSin(t.pitch));
        t.pos.z += static_cast<double>(cosPitch * realSin(t.yaw));

        float pitchTurn = rng.nextFloat();
        pitchTurn -= rng.nextFloat();
        pitchTurn = rng.nextFloat() * pitchTurn;
        float yawTurn = rng.nextFloat();
        yawTurn -= rng.nextFloat();
        yawTurn = rng.nextFloat() * yawTurn;
        t.pitch = t.pitch * pitchScale + pitchChange * 0.1F;
        t.yaw += yawChange * 0.1F;
        yawChange = yawChange * 0.75F + yawTurn * 4.0F;
        pitchChange = pitchChange * 0.9F + (pitchTurn + pitchTurn);

        if (!isRoom) {
            if (t.width > 1.0F && i == splitSegment) {
                for (c_float side : {-HALF_PI_FLOAT, HALF_PI_FLOAT}) {
                    c_i64 seed = rng.nextLongI();
                    c_float branchWidth = rng.nextFloat() * 0.5F + 0.5F;
                    carveUnderwaterCave({seed, t.pos, branchWidth, t.yaw + side, t.pitch / 3.0F, i, t.maxSegment, 1.0});
                }
                return;
            }
            if (rng.nextInt(4) == 0) continue;
        }

        c_float dx = static_cast<float>(t.pos.x) - centerX;
        c_float dz = static_cast<float>(t.pos.z) - centerZ;
        c_float left = static_cast<float>(t.maxSegment - i);
        c_float limit = t.width + 2.0F + 16.0F;
        if (limit * limit < dx * dx + dz * dz - left * left) return;
        if (!isNear(t.pos.x, t.pos.z, width)) continue;
        if (!carveUnderwaterSegment(rng, t.pos, width, height, nullptr, start)) return;
        if (isRoom) return;
    }
}


void PillageCarver::addUnderwaterRavine(RNG& rng, const Pos2D start) {
    if (rng.nextInt(20) != 0) return;

    DoublePos3D pos;
    pos.x = start.x * 16 + rng.nextInt(16);
    c_int maxY = rng.nextInt(40) + 8;
    pos.y = rng.nextInt(maxY) + 20;
    if (static_cast<int>(rng.nextInt()) < 1) pos.y += 15.0;
    pos.z = start.z * 16 + rng.nextInt(16);
    float yaw = rng.nextFloat() * PI_FLOAT;
    yaw += yaw;
    float pitch = rng.nextFloat() - 0.5F;
    pitch = (pitch + pitch) * 0.125F;
    float width = rng.nextFloat() * 3.0F;
    width = rng.nextFloat() * 3.0F + width;
    if (rng.nextFloat() < 0.05F) width += width;
    c_i64 seed = rng.nextLongI();
    carveUnderwaterRavine({seed, pos, width, yaw, pitch, 0, 0, 3.0});
}


void PillageCarver::carveUnderwaterRavine(Tunnel t) {
    RNG rng;
    rng.setSeed(static_cast<u64>(t.seed));
    const DoublePos3D start = t.pos;
    c_int maxSegment = 112 - rng.nextInt(28);
    const RavineShape shape = makeRavineShape(rng);
    c_float centerX = static_cast<float>(m_chunkPos.x * 16 + 8);
    c_float centerZ = static_cast<float>(m_chunkPos.z * 16 + 8);

    float yawChange = 0.0F;
    float pitchChange = 0.0F;

    for (int i = 0; i < maxSegment; ++i) {
        c_float base = realSin(static_cast<float>(i) * PI_FLOAT / static_cast<float>(maxSegment)) * t.width + 1.5F;
        c_float widthScale = rng.nextFloat() * 0.25F + 0.75F;
        c_float heightScale = rng.nextFloat() * 0.25F + 0.75F;
        c_float cosPitch = realCos(t.pitch);
        t.pos.x += static_cast<double>(realCos(t.yaw) * cosPitch);
        t.pos.y += static_cast<double>(realSin(t.pitch));
        t.pos.z += static_cast<double>(realSin(t.yaw) * cosPitch);

        float pitchTurn = rng.nextFloat();
        pitchTurn -= rng.nextFloat();
        pitchTurn = rng.nextFloat() * pitchTurn;
        float yawTurn = rng.nextFloat();
        yawTurn -= rng.nextFloat();
        yawTurn = rng.nextFloat() * yawTurn;
        t.pitch = t.pitch * 0.7F + pitchChange * 0.05F;
        t.yaw += yawChange * 0.05F;
        yawChange = yawChange * 0.5F + yawTurn * 4.0F;
        pitchChange = pitchChange * 0.8F + (pitchTurn + pitchTurn);
        if (rng.nextInt(4) == 0) continue;

        c_float dx = static_cast<float>(t.pos.x) - centerX;
        c_float dz = static_cast<float>(t.pos.z) - centerZ;
        c_float left = static_cast<float>(maxSegment - i);
        c_float limit = t.width + 2.0F + 16.0F;
        if (limit * limit < dx * dx + dz * dz - left * left) return;
        c_float width = base * widthScale;
        if (!isNear(t.pos.x, t.pos.z, width)) continue;
        if (!carveUnderwaterSegment(rng, t.pos, width, base * 3.0F * heightScale, &shape, start)) return;
    }
}


/// @return false when the tunnel does not start in an ocean, it ends at the first block it would change
bool PillageCarver::carveUnderwaterSegment(RNG& rng, const DoublePos3D& pos, c_float width, c_float height,
                                           const RavineShape* shape, const DoublePos3D& start) {
    Box box = getBox(pos, width, height);
    box.y1 = std::clamp(floorInt(pos.y + static_cast<double>(height)) + 1, 1, MAX_HEIGHT);
    box.y0 = std::clamp(floorInt(pos.y - static_cast<double>(height)) - 1, 1, box.y1);
    c_auto posX = static_cast<float>(pos.x);
    c_auto posY = static_cast<float>(pos.y);
    c_auto posZ = static_cast<float>(pos.z);

    for (int x = box.x0; x < box.x1; ++x) {
        c_float dx = (static_cast<float>(x + m_chunkPos.x * 16) + 0.5F - posX) / width;
        for (int z = box.z0; z < box.z1; ++z) {
            c_float dz = (static_cast<float>(z + m_chunkPos.z * 16) + 0.5F - posZ) / width;
            c_float distance = dx * dx + dz * dz;
            if (!(distance < 1.0F)) continue;

            for (int y = std::min(box.y1, SEA_LEVEL_TOP) - 1; y >= box.y0; --y) {
                c_float dy = (static_cast<float>(y) + 0.5F - posY) / height;
                if (shape != nullptr) {
                    if (!(dy * dy / 6.0F + distance * (*shape)[y - 1] < 1.0F)) continue;
                } else if (!(static_cast<double>(dy) > -0.7 && dy * dy + distance < 1.0F)) {
                    continue;
                }
                if (!canReplaceUnderwater(m_chunk->getBlockId(x, y, z))) continue;
                if (!isOceanAt(start.x, start.z)) return false;

                if (y == UNDERWATER_LAVA_LEVEL || (shape != nullptr && y < UNDERWATER_LAVA_LEVEL)) {
                    m_chunk->setBlockId(x, y, z, rng.nextFloat() < 0.25F ? MAGMA_BLOCK_ID : OBSIDIAN_ID);
                } else if (y < UNDERWATER_LAVA_LEVEL) {
                    m_chunk->setBlockId(x, y, z, STILL_LAVA_ID);
                } else {
                    floodBlock(x, y, z);
                }
            }
        }
    }
    return true;
}


void PillageCarver::floodBlock(c_int x, c_int y, c_int z) {
    bool flowsIntoAir = false;
    constexpr int SIDES[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (c_auto& side : SIDES) {
        c_int sideX = x + side[0];
        c_int sideZ = z + side[1];
        if (sideX < 0 || sideX > 15 || sideZ < 0 || sideZ > 15) continue;
        if (m_chunk->getBlockId(sideX, y, sideZ) == AIR_ID) {
            m_chunk->setBlockId(sideX, y, sideZ, FLOWING_WATER_ID);
            flowsIntoAir = true;
        }
    }
    if (!flowsIntoAir) m_chunk->setBlockId(x, y, z, STILL_WATER_ID);
}


bool PillageCarver::canReplaceUnderwater(c_u16 block) {
    switch (block) {
        case AIR_ID:
        case STONE_ID:
        case GRASS_ID:
        case DIRT_ID:
        case FLOWING_WATER_ID:
        case STILL_WATER_ID:
        case FLOWING_LAVA_ID:
        case STILL_LAVA_ID:
        case SAND_ID:
        case GRAVEL_ID:
        case SANDSTONE_ID:
        case OBSIDIAN_ID:
        case MYCELIUM_ID:
        case STAINED_HARDENED_CLAY_ID:
        case HARDENED_CLAY_ID:
        case RED_SANDSTONE_ID:
            return true;
        default:
            return false;
    }
}
