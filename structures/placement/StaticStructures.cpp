#include "StaticStructures.hpp"

#include "common/rng.hpp"
#include "terrain/biomes/biome_t.hpp"


namespace Placement {

    // #######################################################
    //              StaticStructure<Derived>
    // #######################################################

    // defaults
    template<typename Derived>
    c_u64 StaticStructure<Derived>::VALID_BIOMES = 0;
    template<typename Derived>
    int StaticStructure<Derived>::REGION_SIZE = 16;
    template<typename Derived>
    int StaticStructure<Derived>::CHUNK_RANGE = 8;
    template<typename Derived>
    int StaticStructure<Derived>::CHUNK_BOUNDS = 27;
    template<typename Derived>
    bool StaticStructure<Derived>::REDUCED_SPACING = true;

    template<typename Derived>
    Pos2D StaticStructure<Derived>::getRegionChunkPosition(c_i64 worldSeed, c_int regionX, c_int regionZ) {
        RNG rng;
        rng.setSeed(
        static_cast<u64>(
            static_cast<i64>(regionX) * 341873128712ULL +
            static_cast<i64>(regionZ) * 132897987541ULL +
            worldSeed + Derived::SALT));
        return {regionX * REGION_SIZE + rng.nextInt(CHUNK_RANGE), regionZ * REGION_SIZE + rng.nextInt(CHUNK_RANGE)};
    }

    template<typename Derived>
    Pos2D StaticStructure<Derived>::getRegionBlockPosition(c_i64 worldSeed, c_int regionX, c_int regionZ) {
        return (getRegionChunkPosition(worldSeed, regionX, regionZ) << 4) + 8;
    }

    template<typename Derived>
    std::vector<Pos2D> StaticStructure<Derived>::getAllPositions(const Generator *g) {
        return getAllPositionsBounded(g, -g->getWorldCoordinateBounds(), -g->getWorldCoordinateBounds(),
                                      g->getWorldCoordinateBounds(), g->getWorldCoordinateBounds());
    }

    template<typename Derived>
    std::vector<Pos2D>
    StaticStructure<Derived>::getAllPositionsBounded(const Generator *g,
        c_int lowerX, c_int lowerZ, c_int upperX, c_int upperZ
    ) {
        std::vector<Pos2D> positions;
        c_int lowerXRegion = static_cast<int>(std::floor(static_cast<float>(lowerX >> 4) / static_cast<float>(REGION_SIZE)));
        c_int lowerZRegion = static_cast<int>(std::floor(static_cast<float>(lowerZ >> 4) / static_cast<float>(REGION_SIZE)));
        c_int upperXRegion = static_cast<int>(std::floor(static_cast<float>(upperX >> 4) / static_cast<float>(REGION_SIZE)));
        c_int upperZRegion = static_cast<int>(std::floor(static_cast<float>(upperZ >> 4) / static_cast<float>(REGION_SIZE)));
        for (int regionX = lowerXRegion; regionX <= upperXRegion; ++regionX) {
            for (int regionZ = lowerZRegion; regionZ <= upperZRegion; ++regionZ) {
                if (const Pos2D structPos = getRegionBlockPosition(g->getWorldSeed(), regionX, regionZ);
                        verifyChunkPosition(g, structPos.toChunkPos()) && structPos.insideBounds(lowerX, lowerZ, upperX, upperZ))
                    positions.push_back(structPos);
            }
        }
        return positions;
    }

    template<typename Derived>
    bool StaticStructure<Derived>::verifyChunkPosition(const Generator *g, c_int chunkX, c_int chunkZ) {
        // NOTE: unlike DynamicStructure (FjIsFeatureChunk::couldSpawnInChunk, which applies a
        // world-edge margin of XZSize/2-3), the game's static placement checks
        // (VillageFeature/RandomScatteredLargeFeature::isFeatureChunk) only test the biome --
        // they have no world-edge check at all, which is why villages and temples legitimately
        // exist at chunks outside CHUNK_BOUNDS in real saves.
        return Generator::id_matches(g->getBiomeIdAt(1, (chunkX << 4) + 8, (chunkZ << 4) + 8), VALID_BIOMES);
    }


    // #######################################################
    //              StaticStructure<Feature>
    // #######################################################


    template<> c_int StaticStructure<Feature>::SALT = 14357617;
    // Must mirror Feature::getFeatureType(): desert/jungle -> temple, swamp -> hut, snow -> igloo.
    template<>
    c_u64 StaticStructure<Feature>::VALID_BIOMES = makeBiomeBitmask<
        biome_t::desert, biome_t::desert_hills,
        biome_t::jungle, biome_t::jungle_hills,
        biome_t::bamboo_jungle, biome_t::bamboo_jungle_hills,
        biome_t::swamp,
        biome_t::snowy_tundra, biome_t::snowy_taiga
    >();

    void Feature::setWorldSize(const lce::WORLDSIZE worldSize) {
        CHUNK_BOUNDS = getChunkWorldBounds(worldSize);
        // prevent from setting the same values
        c_bool reducedSpacing = worldSize < lce::WORLDSIZE::MEDIUM;
        if (REDUCED_SPACING == reducedSpacing) return;
        REDUCED_SPACING = reducedSpacing;
        REGION_SIZE = reducedSpacing ? 16 : 32;
        CHUNK_RANGE = REGION_SIZE - 8;
    }

    StructureType Feature::getFeatureType(biome_t biome) {
        switch (biome) {
            case biome_t::desert:
            case biome_t::desert_hills:
                return StructureType::DesertPyramid;
            case biome_t::jungle:
            case biome_t::jungle_hills:
            case biome_t::bamboo_jungle:
            case biome_t::bamboo_jungle_hills:
                return StructureType::JunglePyramid;
            case biome_t::swamp:
                return StructureType::SwampHut;
            case biome_t::snowy_tundra:
            case biome_t::snowy_taiga:
                return StructureType::Igloo;
            default:
                return StructureType::NONE;
        }
    }

    StructureType Feature::getFeatureTypeAt(const Generator *g, c_int blockX, c_int blockZ) {
        if (blockX < -g->getWorldCoordinateBounds() || blockX > g->getWorldCoordinateBounds() ||
            blockZ < -g->getWorldCoordinateBounds() || blockZ > g->getWorldCoordinateBounds()) {
            return StructureType::NONE;
        }
        return getFeatureType(g->getBiomeIdAt(1, blockX, blockZ));
    }

    /**
     * Returns a list of locations that a feature CAN spawn in.
     * This calls generator.biomeAt() !!!
     *
     * @param g the generator
     * @return a vector of position + type.
     */
    std::vector<FeatureStructurePair> Feature::getAllFeaturePositions(const Generator *g) {
        return getAllFeaturePositionsBounded(g, -g->getWorldCoordinateBounds(), -g->getWorldCoordinateBounds(),
                                             g->getWorldCoordinateBounds(), g->getWorldCoordinateBounds());
    }


    MU std::vector<std::vector<Pos2D>> Feature::getAllFeaturePositionsSeparated(const Generator *g) {
        auto features = getAllFeaturePositions(g);
        std::vector<std::vector<Pos2D>> separatedFeatures(static_cast<size_t>(StructureType::FEATURE_NUM));
        for (const auto &feature : features) {
            separatedFeatures[static_cast<size_t>(feature.m_type)].push_back(feature.m_pos);
        }
        return separatedFeatures;
    }

    std::vector<FeatureStructurePair>
    Feature::getAllFeaturePositionsBounded(const Generator *g, c_int lowerX, c_int lowerZ, c_int upperX, c_int upperZ) {
        std::vector<FeatureStructurePair> features;
        c_int lowerXRegion = static_cast<int>(std::floor(static_cast<float>(lowerX >> 4) / static_cast<float>(REGION_SIZE)));
        c_int lowerZRegion = static_cast<int>(std::floor(static_cast<float>(lowerZ >> 4) / static_cast<float>(REGION_SIZE)));
        c_int upperXRegion = static_cast<int>(std::floor(static_cast<float>(upperX >> 4) / static_cast<float>(REGION_SIZE)));
        c_int upperZRegion = static_cast<int>(std::floor(static_cast<float>(upperZ >> 4) / static_cast<float>(REGION_SIZE)));
        for (int regionX = lowerXRegion; regionX <= upperXRegion; ++regionX) {
            for (int regionZ = lowerZRegion; regionZ <= upperZRegion; ++regionZ) {
                Pos2D structPos = getRegionBlockPosition(g->getWorldSeed(), regionX, regionZ);
                if (structPos.insideBounds(lowerX, lowerZ, upperX, upperZ)) {
                    StructureType structureType = getFeatureTypeAt(g, structPos);
                    if (structureType != StructureType::NONE)
                        features.emplace_back(structPos, structureType);
                }
            }
        }
        return features;
    }

    // #######################################################
    //             StaticStructure<Village<bool>>
    // #######################################################


    template<>
    MU c_int StaticStructure<Village<false>>::SALT = 10387312;
    template<>
    c_u64 StaticStructure<Village<false>>::VALID_BIOMES = makeBiomeBitmask<
        biome_t::plains, biome_t::desert, biome_t::taiga,
        biome_t::ice_plains, biome_t::cold_taiga, biome_t::savanna
    >();

    template<>
    MU c_int StaticStructure<Village<true>>::SALT = 10387312;
    template<>
    MU int StaticStructure<Village<true>>::CHUNK_RANGE = 7;
    template<>
    c_u64 StaticStructure<Village<true>>::VALID_BIOMES = makeBiomeBitmask<
        biome_t::plains, biome_t::desert, biome_t::taiga,
        biome_t::ice_plains, biome_t::cold_taiga, biome_t::savanna
    >();

    template<bool PS4Village>
    void Village<PS4Village>::setWorldSize(const lce::WORLDSIZE worldSize) {
        Village::CHUNK_BOUNDS = getChunkWorldBounds(worldSize);
        // prevent from setting the same values
        bool reducedSpacing = worldSize < lce::WORLDSIZE::MEDIUM;
        if (Village::REDUCED_SPACING == reducedSpacing) return;
        Village::REDUCED_SPACING = reducedSpacing;
        Village::REGION_SIZE = reducedSpacing ? 16 : 32;
        Village::CHUNK_RANGE = Village::REGION_SIZE - 8;
    }

    // #######################################################
    //             StaticStructure<OceanRuin>
    // #######################################################

    template<>
    MU c_int StaticStructure<OceanRuin>::SALT = 14357617;
    template<>
    MU int StaticStructure<OceanRuin>::REGION_SIZE = 8;
    template<>
    MU int StaticStructure<OceanRuin>::CHUNK_RANGE = 6;
    template<>
    c_u64 StaticStructure<OceanRuin>::VALID_BIOMES = makeBiomeBitmask<
        biome_t::ocean, biome_t::deep_ocean, biome_t::warm_ocean, biome_t::deep_warm_ocean,
        biome_t::lukewarm_ocean, biome_t::deep_lukewarm_ocean, biome_t::cold_ocean,
        biome_t::deep_cold_ocean, biome_t::frozen_ocean, biome_t::deep_frozen_ocean
    >();

    void OceanRuin::setWorldSize(const lce::WORLDSIZE worldSize) { CHUNK_BOUNDS = getChunkWorldBounds(worldSize); }


} // namespace Placement

template
class Placement::StaticStructure<Placement::Feature>;

template
class Placement::Village<false>;

template
class Placement::Village<true>;

template
class Placement::StaticStructure<Placement::Village<false>>;

template
class Placement::StaticStructure<Placement::Village<true>>;

template
class Placement::StaticStructure<Placement::OceanRuin>;
