#include "generator.hpp"

#include "biomes/beta_biomes.hpp"
#include "biomes/biome.hpp"
#include "common/StringHash.hpp"
#include "common/range.hpp"
#include "common/rng.hpp"
#include "lce/blocks/blockID.hpp"
#include "structures/__include.hpp"
#include "terrain/Chunk.hpp"
#include "terrain/World.hpp"
#include "terrain/biomes/biomeDepthAndScale.hpp"
#include "terrain/noise/noise.hpp"


Generator::Generator(const WorldConfig &config) : m_config(config) {
    this->setup();
}

Generator::Generator(const lce::CONSOLE console, const LCEVERSION version,
                     const lce::WORLDSIZE size, const lce::BIOMESCALE scale, const WORLDGENERATOR worldGen)
    : Generator(console, version, 0, size, scale, worldGen) {
}

Generator::Generator(const lce::CONSOLE console, const LCEVERSION version, c_i64 seed, const lce::WORLDSIZE size,
                     const lce::BIOMESCALE scale, const WORLDGENERATOR worldGen)
    : m_config(seed, console, version, size, scale, worldGen) {
    this->setup();
}

Generator::Generator(const lce::CONSOLE console, const LCEVERSION version, const std::string &seed,
                     const lce::WORLDSIZE size,
                     const lce::BIOMESCALE scale, const WORLDGENERATOR worldGen)
    : Generator(console, version, StringHash::hash(seed), size, scale, worldGen) {
}

Generator::Generator(const Generator &other) {
    *this = other; // use the compiler-generated copy-assignment for a default-like copy
    setupLayerStack(&this->m_layerStack, this->getLCEVersion(), this->getBiomeScale());
    setLayerSeed(this->m_layerStack.entry_1, static_cast<u64>(this->getWorldSeed()));
}

void Generator::setup() {
    // structure placement statics depend on the world size (region size / chunk range /
    // world-edge margin); keep them in sync with this generator's config.
    Placement::setWorldSize(this->getWorldSize());
    this->m_biomeCaches.reserve(5); // for scales 1, 4, 16, 64, 256
    for (int cacheScale = 1; cacheScale <= 256; cacheScale <<= 2) {
        this->m_biomeCaches.emplace_back(cacheScale, this->m_config.getWorldBounds() >> (cacheScale >> 1));
    }
    setupLayerStack(&this->m_layerStack, this->getLCEVersion(), this->getBiomeScale());
    setLayerSeed(this->m_layerStack.entry_1, static_cast<u64>(this->getWorldSeed()));
}


/**
 * Initializes the generator for a given world seed in the overworld.
 *
 * @param seed world seed to apply
 */
void Generator::applyWorldSeed(c_i64 seed) {
    // avoid setting up again when it's the same
    if (this->getWorldSeed() == seed) return;

    this->m_config.setWorldSeed(seed);
    setLayerSeed(this->m_layerStack.entry_1, static_cast<u64>(seed));
    m_chunk_noise.initialized = false; // will be setup on next access
    this->reloadCache();
}


/**
 * Initializes the generator for a given world seed in the overworld.
 *
 * @param seed world seed to apply
 */
void Generator::applyWorldSeed(const std::string &seed) {
    applyWorldSeed(StringHash::hash(seed));
}

void Generator::generateCache(c_u32 scale) {
    if (scale > 256) return;
    const int trailingZeros = CTZ(scale);
    const auto arrIndex = static_cast<size_t>(trailingZeros >> 1);
    c_int minBound = -(this->getWorldCoordinateBounds() >> trailingZeros);
    c_int worldSizeBounds = -minBound << 1;
    biome_t *biomes = getBiomeRange(scale, minBound, minBound, worldSizeBounds, worldSizeBounds);
    this->m_biomeCaches[arrIndex].setBiomes(biomes);
}

void Generator::generateCachesUpTo(c_u32 maxScale) {
    const int maxScaleTrailingZeros = CTZ(maxScale);
    if (maxScale >> maxScaleTrailingZeros != 1) {
        std::cout << "generateCaches(): maxScale must be a power of 4" << std::endl;
        exit(1);
    }
    for (u32 scale = maxScale; scale >= 1; scale >>= 2) {
        const int trailingZeros = CTZ(scale);
        const auto arrIndex = static_cast<size_t>(trailingZeros >> 1);
        const int minBound = -(this->getWorldCoordinateBounds() >> trailingZeros);
        const int worldSizeBounds = -minBound << 1;
        const Range r = {scale, minBound, minBound, worldSizeBounds, worldSizeBounds};
        biome_t *ids = allocCache(r);
        // copy over the biomes from the previous scale if it exists
        if (scale <= 64) {
            const int prevTrailingZeros = CTZ(scale << 2);
            const auto prevArrIndex = static_cast<size_t>(prevTrailingZeros >> 1);
            const BiomeCache &prevScale = this->m_biomeCaches[prevArrIndex];
            if (prevScale.isGenerated()) {
                memcpy(ids, prevScale.getBiomes(),
                    static_cast<u64>(prevScale.getBox().getArea()) * sizeof(biome_t));
            }
        }
        genBiomes(ids, r);
        this->m_biomeCaches[arrIndex].setBiomes(ids);
    }
}

void Generator::generateAllCaches() {
    this->generateCachesUpTo(256);
}

void Generator::reloadCache() {
    for (auto &cache: this->m_biomeCaches) {
        if (cache.isGenerated()) {
            generateCache(cache.getScale());
        }
    }
}

void Generator::setupNoiseStack() const {
    m_chunk_noise.rng.setSeed(static_cast<u64>(this->getWorldSeed()));
    if (this->isBeta()) {
        // beta 1.6.6 order: f912_k, f911_l, f910_m, f909_n, f908_o, f922_a, f921_b, mobSpawnerNoise.
        m_chunk_noise.maxLimitPerlinNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.minLimitPerlinNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.mainPerlinNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.sandNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.stoneNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.scaleNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.depthNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.mobSpawnerNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);

        m_chunk_noise.rng.setSeed(static_cast<u64>(this->getWorldSeed() * 9871LL));
        m_chunk_noise.tempNoise.setNoiseGeneratorPerlin(m_chunk_noise.rng);
        m_chunk_noise.rng.setSeed(static_cast<u64>(this->getWorldSeed() * 39811LL));
        m_chunk_noise.humidNoise.setNoiseGeneratorPerlin(m_chunk_noise.rng);
        m_chunk_noise.rng.setSeed(static_cast<u64>(this->getWorldSeed() * 543321LL));
        m_chunk_noise.detailNoise.setNoiseGeneratorPerlin(m_chunk_noise.rng);
    } else {
        m_chunk_noise.minLimitPerlinNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.maxLimitPerlinNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.mainPerlinNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.surfaceNoise.setNoiseGeneratorPerlin(m_chunk_noise.rng);
        m_chunk_noise.scaleNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
        m_chunk_noise.depthNoise.setNoiseGeneratorOctaves(m_chunk_noise.rng);
    }
    m_chunk_noise.initialized = true;
}


const ChunkNoise& Generator::getChunkNoise() const {
    // if noise is accessed without this generator first being passed to a world object (which calls setupNoiseStack())
    if (!m_chunk_noise.initialized) this->setupNoiseStack();
    return m_chunk_noise;
}


MU void Generator::changeLCEVersion(const LCEVERSION versionIn) {
    // avoid setting up again when it's the same
    if (this->getLCEVersion() == versionIn) return;

    this->m_config.setLCEVersion(versionIn);
    m_chunk_noise.initialized = false; // noise stack differs between PISTONS (beta) and modern
    setupLayerStack(&this->m_layerStack, versionIn, this->getBiomeScale());
    //reapply the layers' seed
    setLayerSeed(this->m_layerStack.entry_1, static_cast<u64>(this->getWorldSeed()));
    this->reloadCache();
}

/**
 * Change the biome size.
 *
 * @param size new biome size to apply
 */
MU void Generator::changeBiomeSize(const lce::BIOMESCALE size) {
    // avoid setting up again when it's the same
    if (this->getBiomeScale() == size) return;

    this->m_config.setBiomeScale(size);
    setupLayerStack(&this->m_layerStack, this->getLCEVersion(), size);
    //reapply the layers' seed
    setLayerSeed(this->m_layerStack.entry_1, static_cast<u64>(this->getWorldSeed()));
    this->reloadCache();
}

/**
 * Change the world size.
 *
 * @param size new world size to apply
 */
MU void Generator::changeWorldSize(const lce::WORLDSIZE size) {
    // avoid recalculating when it's the same
    if (this->getWorldSize() == size) return;

    this->m_config.setWorldSize(size);
    Placement::setWorldSize(size);
    this->reloadCache();
}

/**
 * Calculates the buffer size (number of ints) required to generate a 2D plane
 * The function allocCache() can be used afterward to allocate the corresponding int
 * buffer using malloc().
 *
 * @param scale the scale for generating biomes
 * @param sx width to generate
 * @param sz height to generate
 * @return size to malloc()
 */
size_t Generator::getMinCacheSize(c_u32 scale, c_int sx, c_int sz) const {
    if (this->isBeta()) {
        return static_cast<size_t>(sx) * static_cast<size_t>(sz);
    }
    // recursively check the layer stack for the max buffer
    const Layer *layerForScale = getLayerForScale(scale);
    if (!layerForScale) {
        printf("getMinCacheSize(): failed to determine scaled layerForScale\n");
        exit(1);
    }
    return getMinLayerCacheSize(layerForScale, sx, sz);
}

/// TODO: make it i8 array as biome ids don't go higher than 255; will need to refactor all uses of biomes
/**
 * Allocates the biome cache given the range.
 *
 * @param range .
 * @return pointer to the biome cache
 */
biome_t *Generator::allocCache(const Range &range) const {
    const size_t len = getMinCacheSize(range.scale, range.sx, range.sz);
    return static_cast<biome_t *>(calloc(len, sizeof(biome_t)));
}

/**
 * Generates the biomes for a 2D plane scaled range given by 'r'.
 * The required length of the cache can be determined with getMinCacheSize().
 *
 * @param[in,out] cache input: allocated cache
 * output: generated biomes in cache,
 * biome ids can be accessed by indexing as: cache[ z * r.sx + x ]
 * where (x,z) is a relative position inside the 2D plane.
 * @param[in] range the range to generate the biomes in
 * @return zero upon success
 */
biome_t Generator::getBetaBiomeIdAt(c_int x, c_int z) const {
    const ChunkNoise &n = this->getChunkNoise();
    std::array<double, 1> t{}, h{}, d{};

    // Scales are beta's, divided by 1.5 inside NoiseGeneratorOctaves2.func_4111_a.  The last
    // template argument (Lacunarity) is beta's "persistence" parameter: 0.25 / 1/3 / 0.5882.
    n.tempNoise .template getRegionBeta<1, 1, 0.025 / 1.5, 0.025 / 1.5, 0.5, 0.25>(t, x, z);
    n.humidNoise.template getRegionBeta<1, 1, 0.05  / 1.5, 0.05  / 1.5, 0.5, 1.0 / 3.0>(h, x, z);
    n.detailNoise.template getRegionBeta<1, 1, 0.25 / 1.5, 0.25 / 1.5, 0.5, 0.5882352941176471>(d, x, z);

    // WorldChunkManager.loadBlockGeneratorData post-processing.
    const double detail = d[0] * 1.1 + 0.5;
    double temperature = (t[0] * 0.15 + 0.7) * 0.99 + detail * 0.01;
    double humidity = (h[0] * 0.15 + 0.5) * 0.998 + detail * 0.002;

    temperature = 1.0 - (1.0 - temperature) * (1.0 - temperature);
    if (temperature < 0.0) temperature = 0.0;
    if (humidity < 0.0) humidity = 0.0;
    if (temperature > 1.0) temperature = 1.0;
    if (humidity > 1.0) humidity = 1.0;

    return beta_biomes::from_lookup(temperature, humidity);
}

i32 Generator::genBiomes(biome_t *cache, const Range &range) const {
    // beta 1.6.6 has no GenLayer stack - every biome comes from the temperature/humidity ladder.
    if (this->isBeta()) {
        const int step = static_cast<int>(range.scale ? range.scale : 1);
        const int bx = range.x * step;
        const int bz = range.z * step;
        for (int z = 0; z < range.sz; ++z) {
            for (int x = 0; x < range.sx; ++x) {
                cache[z * range.sx + x] = getBetaBiomeIdAt(bx + x * step, bz + z * step);
            }
        }
        return 0;
    }

    const Layer *layerForScale = getLayerForScale(range.scale);
    if (!layerForScale) return false;
    genArea(layerForScale, cache, range.x, range.z, range.sx, range.sz);
    return 0;
}

/**
 * Gets the biome for a specified scaled position. The scale may be any of these values:
 * 1, 4, 16, 64, or 256. Note that the scale should
 * be either 1 or 4, for block or biome coordinates respectively.
 *
 * @param scale the scale for generating biomes
 * @param x coordinate to generate the biome at
 * @param z coordinate to generate the biome at
 * @return biome id or -1 if failed
 */
biome_t Generator::getBiomeIdAt(c_u32 scale, c_int x, c_int z) const {
    if (biome_t *biomeCache = getCacheAtBlock(scale, x, z); *biomeCache != biome_t::none) return *biomeCache;

    const Range r = {scale, x, z, 1, 1};
    biome_t *ids = allocCache(r);
    const bool status = genBiomes(ids, r);
    biome_t id;

    if (status == 0)
        id = ids[0];
    else
        id = biome_t::none;

    free(ids);
    return id;
}

/**
 * Generates a biome range (x -> x + w, z -> z + h).
 *
 * @param scale the scale for generating biomes
 * @param x top coordinate to generate
 * @param z left coordinates to generate
 * @param w width to generate
 * @param h height to generate
 * @return Cache of generated biomes.
 */
biome_t *Generator::getBiomeRange(c_u32 scale, c_int x, c_int z, c_int w, c_int h) const {
    const Range r = {scale, x, z, w, h};
    biome_t *ids = allocCache(r);
    genBiomes(ids, r);
    return ids;
}


biome_t *Generator::getCacheAtBlock(u32 scale, int x, int z) const {
    static biome_t outside_world = biome_t::none;

    const auto cacheVecPos = static_cast<size_t>(CTZ(scale) / 2); // Count trailing zeros to get the index
    // std::cout << cacheVecPos << std::endl;
    if (this->m_biomeCaches[cacheVecPos].isGenerated()) {
        // get the biome stored in the cache
        const BiomeCache &cache = this->m_biomeCaches[cacheVecPos];
        const BoundingBox &bounds = cache.getBox();
        if (!bounds.isVecInside({x, 0, z})) {
            return &outside_world;
        }
        return &cache.getBiomes()[(z + bounds.m_maxZ) * (bounds.m_maxX * 2) + (x + bounds.m_maxX)];
    }

    return &outside_world;
}

biome_t *Generator::getWorldBiomes(c_u32 scale) const {
    const auto cacheVecPos = static_cast<size_t>(CTZ(scale) / 2); // Count trailing zeros to get the index
    if (this->m_biomeCaches[cacheVecPos].isGenerated()) {
        // get the biome stored in the cache
        return this->m_biomeCaches[cacheVecPos].getBiomes();
    }

    return nullptr;
}

/**
 * Returns the default layer that corresponds to the given scale.
 *
 * @param scale the supported scales are {1, 4, 16, 64, 256}.
 */
Layer *Generator::getLayerForScale(c_u32 scale) const {
    switch (scale) {
        case 1:
            return this->m_layerStack.entry_1;
        case 4:
            return this->m_layerStack.entry_4;
        case 16:
            return this->m_layerStack.entry_16;
        case 64:
            return this->m_layerStack.entry_64;
        case 256:
            return this->m_layerStack.entry_256;
        default:
            return nullptr;
    }
}


//==============================================================================
// Checking Biomes & Biome Helper Functions
//==============================================================================

/**
 * Checks the surrounding 'rad' blocks from origin (x, z) for all valid biomes.
 *
 * @param x x-center coordinate to check valid biomes at
 * @param z z-center coordinate to check valid biomes at
 * @param rad block radius to check for valid biomes
 * @param validBiomes u64 value of the valid base biomes
 * @param mutatedValidBiomes u64 value of the valid mutated biomes
 * @return true if all the biomes are valid within the radius
 */
bool Generator::areBiomesViable(c_int x, c_int z, c_int rad, c_u64 validBiomes,
                                c_u64 mutatedValidBiomes) const {
    if (x - rad < -this->getWorldCoordinateBounds() || x + rad >= this->getWorldCoordinateBounds() ||
        z - rad < -this->getWorldCoordinateBounds() || z + rad >= this->getWorldCoordinateBounds()) {
        return false;
    }


    biome_t *ids = nullptr;
    c_int x1 = (x - rad) >> 2, x2 = (x + rad) >> 2;
    c_int z1 = (z - rad) >> 2, z2 = (z + rad) >> 2;

    /*if (rad > 5) {
        // check corners
        const Pos2D corners[4] = {{x1, z1}, {x2, z2}, {x1, z2}, {x2, z1}};
        for (int i = 0; i < 4; i++) {
            const int id = getBiomeIdAt(4, corners[i].x, corners[i].z);
            if (id < 0 || !id_matches(id, validBiomes, mutatedValidBiomes)) goto L_no;
        }
    }*/

    bool viable = true; {
        if (this->m_biomeCaches[1].isGenerated()) {
            for (int zPos = z1; zPos <= z2; ++zPos) {
                for (int xPos = x1; xPos <= x2; ++xPos) {
                    const biome_t *id = getCacheAtBlock(4, xPos, zPos);
                    if (id == nullptr || *id == biome_t::none ||
                        !id_matches(*id, validBiomes, mutatedValidBiomes)) goto L_no;
                }
            }
        } else {
            const int sx = x2 - x1 + 1;
            const int sz = z2 - z1 + 1;
            ids = this->getBiomeRange(4, x1, z1, sx, sz);
            if ((viable = ids != nullptr)) {
                for (size_t i = 0; i < sx * sz; i++) {
                    if (!id_matches(ids[i], validBiomes, mutatedValidBiomes)) goto L_no;
                }
            }
        }
    }
    goto L_ok;
L_no:
    viable = false;
L_ok:
    if (ids) free(ids);
    return viable;
}

/**
 * Finds a valid biome within 'rad' blocks from origin (x, z) with the rng state 'rng'.
 *
 * @param[in] x center coordinates to check valid biomes at
 * @param[in] z center coordinates to check valid biomes at
 * @param[in] radius block radius to find valid biomes
 * @param[in] validBiomes u64 value of the valid base biomes
 * @param[in] rng pointer to the rng state
 * @param[out] passes returns the total amount of positions picked
 * @return the found position, not found if passes = 0
 */
Pos2D Generator::locateBiome(const int x, const int z, const int radius,
                             const u64 validBiomes, RNG &rng, int *passes,
                             const u64 mutatedValidBiomes) const {
    Pos2D out = {x, z};
    if (this->getWorldGenerator() == WORLDGENERATOR::FLAT) {
        if (!id_matches(this->getFixedBiome(), validBiomes, mutatedValidBiomes)) return {x, z};
        if (passes != nullptr) *passes = 1;
        int rx = 0, rz = 0;
        const int randomRange = radius * 2 + 1;
        if (lce::isXbox(this->getConsole())) {
            rz = rng.nextInt(randomRange);
            rx = rng.nextInt(randomRange);
        } else {
            rx = rng.nextInt(randomRange);
            rz = rng.nextInt(randomRange);
        }
        return {(x - radius) + rx, (z - radius) + rz};
    }

    int found = 0;

    biome_t *ids = nullptr;
    c_int x1 = (x - radius) >> 2;
    c_int z1 = (z - radius) >> 2;
    c_int x2 = (x + radius) >> 2;
    c_int z2 = (z + radius) >> 2;
    c_int width = (radius >> 1) + 1;
    c_int height = (radius >> 1) + 1;

    if (this->m_biomeCaches[1].isGenerated()) {
        for (int zPos = z1; zPos <= z2; ++zPos) {
            for (int xPos = x1; xPos <= x2; ++xPos) {
                const biome_t *id = getCacheAtBlock(4, xPos, zPos);
                if (id == nullptr || !id_matches(*id, validBiomes, mutatedValidBiomes)) continue;
                if (found == 0 || rng.nextInt(found + 1) == 0) {
                    out.x = xPos * 4;
                    out.z = zPos * 4;
                    ++found;
                }
            }
        }
    } else {
        ids = getBiomeRange(4, x1, z1, width, height);

        for (int i = 0; i < width * height; i++) {
            if (!id_matches(ids[i], validBiomes, mutatedValidBiomes)) continue;
            if (found == 0 || rng.nextInt(found + 1) == 0) {
                out.x = (x1 + i % width) * 4;
                out.z = (z1 + i / width) * 4;
                ++found;
            }
        }
    }

    if (ids) free(ids);
    if (passes != nullptr) *passes = found;

    return out;
}

/**
 * Generates the approximate terrain height range (x -> x + w, z -> z + h) into 'y'.
 *
 * @param[in,out] y Pointer to the cached y values
 * @param[out] ids if 'ids' != 0, it will store the biome id
 * @param[in] sn SurfaceNoise instance pointer
 * @param[in] x top left coordinates to generate
 * @param[in] z top left coordinates to generate
 * @param[in] w width to generate
 * @param[in] h height to generate
 * @return zero on success
 */
int Generator::mapApproxHeight(float *y, biome_t *ids, const SurfaceNoise *sn,
                               c_int x, c_int z, c_int w, c_int h) const {
    // with 10 / (sqrt(i**2 + j**2) + 0.2)
    constexpr float biome_kernel[25] = {
        3.302044127F, 4.104975761F, 4.545454545F, 4.104975761F, 3.302044127F, 4.104975761F, 6.194967155F,
        8.333333333F, 6.194967155F, 4.104975761F, 4.545454545F, 8.333333333F, 50.00000000F, 8.333333333F,
        4.545454545F, 4.104975761F, 6.194967155F, 8.333333333F, 6.194967155F, 4.104975761F, 3.302044127F,
        4.104975761F, 4.545454545F, 4.104975761F, 3.302044127F,
    };

    auto *depth = static_cast<double *>(malloc(sizeof(double) * 2 * w * h));
    double *scale = depth + w * h;
    i64 i, j;

    const Range r = {4, x - 2, z - 2, w + 5, h + 5};

    biome_t *cache = allocCache(r);
    genBiomes(cache, r);

    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            double d0, s0;
            double wt = 0, ws = 0, wd = 0;
            const biome_t id0 = cache[(j + 2) * r.sx + (i + 2)];
            getBiomeDepthAndScale<true, true, false, false>(id0, &d0, &s0, nullptr, nullptr);
            // getBiomeDepthAndScale(id0, &d0, &s0, nullptr);

            for (int jj = 0; jj < 5; jj++) {
                for (int ii = 0; ii < 5; ii++) {
                    double d, s, inv;
                    const biome_t id = cache[(j + jj) * r.sx + (i + ii)];
                    getBiomeDepthAndScale<true, true, false, true>(id, &d, &s, nullptr, &inv);
                    // getBiomeDepthAndScale(id, &d, &s, nullptr);
                    float weight = biome_kernel[jj * 5 + ii] * inv; // / (d + 2.0F);
                    if (d > d0) weight *= 0.5;
                    ws += s * weight;
                    wd += d * weight;
                    wt += weight;
                }
            }
            ws /= wt;
            wd /= wt;
            ws = ws * 0.9 + 0.1;
            wd = (wd * 4.0 - 1) / 8;
            ws = 96 / ws;
            wd = wd * 17. / 64;
            depth[j * w + i] = wd;
            scale[j * w + i] = ws;
            if (ids) ids[j * w + i] = id0;
        }
    }
    free(cache);

    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            const int px = x + static_cast<int>(i);
            const int pz = z + static_cast<int>(j);
            double off = sampleOctaveAmp(this, &sn->octaveDepth, px * 200, 10, pz * 200, 1, 0, 1);
            off *= 65535. / 8000;
            if (off < 0) off = -0.3 * off;
            off = off * 3 - 2;
            if (off > 1) off = 1;
            off *= 17. / 64;
            if (off < 0) off *= 1. / 28;
            else
                off *= 1. / 40;

            double vmin = 0, vmax = 0;
            int ytest = 8, ymin = 0, ymax = 32;
            do {
                double v[2];
                for (int k = 0; k < 2; k++) {
                    const int py = ytest + k;
                    double n0 = sampleSurfaceNoise(this, sn, px, py, pz);
                    double fall = 1 - 2 * py / 32.0 + off - 0.46875;
                    fall = scale[j * w + i] * (fall + depth[j * w + i]);
                    n0 += (fall > 0 ? 4 * fall : fall);
                    v[k] = n0;
                    if (n0 >= 0 && py > ymin) {
                        ymin = py;
                        vmin = n0;
                    }
                    if (n0 < 0 && py < ymax) {
                        ymax = py;
                        vmax = n0;
                    }
                }
                double dy = v[0] / (v[0] - v[1]);
                dy = (dy <= 0 ? floor(dy) : ceil(dy)); // round away from zero
                ytest += static_cast<int>(dy);
                if (ytest <= ymin) ytest = ymin + 1;
                if (ytest >= ymax) ytest = ymax - 1;
            } while (ymax - ymin > 1);

            y[j * w + i] = 8 * (vmin / (vmin - vmax) + ymin);
        }
    }
    free(depth);
    return 0;
}


/**
 * Estimates the spawn by only calling locateBiome.
 *
 * @param rng the current rng state
 * @return found spawn block coordinates, if not found, then (8, 8)
 */
Pos2D Generator::estimateSpawn(RNG &rng) const {
    int found;

    rng.setSeed(static_cast<u64>(getWorldSeed()));
    c_u64 mutatedBiomes = (getLCEVersion() == LCEVERSION::PILLAGE) ? Generator::PILLAGE_SPAWN_BIOMES_MUTATED : 0;
    Pos2D spawn = locateBiome(0, 0, 256, Generator::SPAWN_BIOMES, rng, &found, mutatedBiomes);
    if (!found) spawn.x = spawn.z = 8;

    return spawn;
}

bool Generator::isSpawnBlock(const ChunkPrimer &chunk, c_i32 x, c_i32 z, c_i32 seaLevel) {
    i32 y = seaLevel;
    while (y < 255 && chunk.getBlockId(x & 15, y + 1, z & 15) != lce::blocks::AIR_ID) ++y;
    return chunk.getBlockId(x & 15, y, z & 15) == lce::blocks::GRASS_ID;
}

/// Fast approximate spawn search (or exact chunk-based spawn when accurate == true).
MU Pos2D Generator::getSpawnBlock(c_bool accurate) const {
    if (accurate) return getAccurateSpawnBlock();

    RNG rng;
    Pos2D spawn = estimateSpawn(rng);
    if (this->getWorldGenerator() == WORLDGENERATOR::FLAT) return spawn;

    c_i32 bounds = this->getWorldCoordinateBounds();
    auto step = [&rng, bounds](c_i32 value) {
        c_i32 plus = rng.nextInt(64);
        c_i32 minus = rng.nextInt(64);
        c_i32 next = value + plus - minus;
        return (next >= bounds || next < -bounds) ? 0 : next;
    };

    SurfaceNoise sn;
    initSurfaceNoise(&sn, lce::DIMENSION::OVERWORLD, static_cast<u64>(getWorldSeed()));

    float y;
    biome_t id = biome_t::none;
    int grass = 0;

    for (int i = 0; i < 1000; i++) {
        MU const int res = mapApproxHeight(&y, &id, &sn, spawn.x >> 2, spawn.z >> 2, 1, 1);
        getBiomeDepthAndScale<false, false, true, false>(id, nullptr, nullptr, &grass, nullptr);

        if (grass > 0 && y >= static_cast<float>(grass)) break;

        spawn.x = step(spawn.x);
        spawn.z = step(spawn.z);
    }

    return spawn;
}

MU Pos2D Generator::getAccurateSpawnBlock(c_i64 previousSeed) const {
    Biome::registerBiomes();

    RNG rng;
    Pos2D spawn = estimateSpawn(rng);
    if (this->getWorldGenerator() == WORLDGENERATOR::FLAT) return spawn;

    c_i32 bounds = this->getWorldCoordinateBounds();
    c_i32 seaLevel = this->isBeta() ? 64 : 63;
    auto step = [&rng, bounds](c_i32 value) {
        c_i32 plus = rng.nextInt(64);
        c_i32 minus = rng.nextInt(64);
        c_i32 next = value + plus - minus;
        return (next >= bounds || next < -bounds) ? 0 : next;
    };

    // The game carves each chunk before checking for grass, so caves/ravines can remove grass or expose a lower block.
    World world(this);
    for (int i = 0; i < 1000; i++) {
        const Pos2D chunkPos = {spawn.x >> 4, spawn.z >> 4};
        ChunkPrimer *chunk = world.getChunk(chunkPos);
        if (chunk == nullptr) {
            chunk = Chunk::provideNewChunk(*this, chunkPos, previousSeed);
            world.addChunk(chunkPos, chunk);
            Chunk::populateCaves(world, chunkPos);
        }
        if (isSpawnBlock(*chunk, spawn.x, spawn.z, seaLevel)) break;

        spawn.x = step(spawn.x);
        spawn.z = step(spawn.z);
    }

    return spawn;
}

/**
 * Overload function for that allows for using Pos2D as position in locateBiome.
 *
 * @see Pos2D locateBiome(int x, int z, int radius, c_u64& validBiomes, u64* rng, int* passes) const
 * @param[in] pos center coordinates to check valid biomes at
 * @param[in] radius block radius to find valid biomes
 * @param[in] validBiomes u64 value of the valid base biomes
 * @param[in] rng pointer to the rng state
 * @param[out] passes returns the total amount of positions picked
 * @param[in] mutatedValidBiomes u64 value of the valid mutated biomes (id >= 128)
 * @return the found position, not found if passes = 0
 */
Pos2D Generator::locateBiome(const Pos2D pos, const int radius, const uint64_t validBiomes, RNG &rng,
                             int *passes, const u64 mutatedValidBiomes) const {
    return locateBiome(pos.x, pos.z, radius, validBiomes, rng, passes, mutatedValidBiomes);
}

/**
 * Overload function for that allows for using Pos2D as position in areBiomesViable.
 *
 * @see bool areBiomesViable(int x, int z, int rad, const char* validBiomes) const
 * @param pos center coordinates to check valid biomes at
 * @param rad block radius to check for valid biomes
 * @param validBiomes u64 value of the valid base biomes
 * @param mutatedValidBiomes u64 value of the valid mutated biomes
 * @return true if all the biomes are valid within the radius
 */
MU bool Generator::areBiomesViable(const Pos2D pos, const int rad, const uint64_t validBiomes,
                                   const uint64_t mutatedValidBiomes) const {
    return areBiomesViable(pos.x, pos.z, rad, validBiomes, mutatedValidBiomes);
}

/**
 * Checks the given id against the valid biomes.
 *
 * @param id biome id to check
 * @param validBiomes u64 value of the valid base biomes
 * @param mutatedValidBiomes u64 value of the valid mutated biomes
 * @return true if the biome id exists in the valid biomes
 */
bool Generator::id_matches(const biome_t idIn, c_u64 validBiomes, c_u64 mutatedValidBiomes) {
    if (idIn == biome_t::none) return false;
    // beta ids (200-209) don't fit a u64 mask - compare their modern equivalent instead.
    const biome_t id = beta_biomes::canonical(idIn);
    const int _id = static_cast<int>(id);
    return _id < 128
        ? (validBiomes & (1ULL << _id)) != 0
        : (mutatedValidBiomes & (1ULL << (_id - 128))) != 0;
}

/**
 * Overload function for that allows for using Pos2D as position in genBiomes.
 *
 * @see int getBiomeAt(int scale, int x, int z) const
 * @param scale the scale for generating biomes
 * @param pos coordinates to generate the biome at
 * @return biome id or -1 if failed
 */
biome_t Generator::getBiomeIdAt(c_u32 scale, const Pos2D pos) const { return getBiomeIdAt(scale, pos.x, pos.z); }


/**
 * Overload function for that allows for using Pos2D as position in genBiomes.
 *
 * @see int getBiomeAt(int scale, int x, int z) const
 * @param scale the scale for generating biomes
 * @param pos coordinates to generate the biome at
 * @return biome id or -1 if failed
 */
biome_t Generator::getBiomeIdAt(c_u32 scale, const Pos3D pos) const { return getBiomeIdAt(scale, pos.x, pos.z); }

Biome *Generator::getBiomeAt(c_u32 scale, c_int x, c_int z) const {
    return Biome::getBiomeForId(this->getBiomeIdAt(scale, x, z));
}
