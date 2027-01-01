#include "stronghold.hpp"
#include "common/constants.hpp"
#include "common/rng.hpp"


namespace Placement {
    bool Stronghold::useFarStronghold = false;

    std::vector<Pos2D> Stronghold::getWorldPositions(const Generator &g) {
        RNG rng;
        Pos2D p{};
        int out = 0;
        int multiplier = 0;
        c_bool xboxStronghold = lce::isXbox(g.getConsole());
        c_bool isPillage = g.getLCEVersion() == LCEVERSION::PILLAGE;
        c_bool useExtendedAttempts = (g.getConsole() == lce::CONSOLE::XBOX1) || isPillage;
        c_int maxAttempts = useExtendedAttempts ? 30 : 10;
        c_u64 mutatedBiomes = isPillage ? stronghold_mutated_biomes_pillage : 0;
        const auto strongholdCount = static_cast<size_t>(g.getStrongholdCount());
        std::vector<Pos2D> worldPositions(strongholdCount);
        rng.setSeed(static_cast<u64>(g.getWorldSeed()));

        double angle = static_cast<double>(TWO_PI_FLOAT) * rng.nextDouble();

        for (int attempts = 0; attempts < maxAttempts && !out; ++attempts) {
            for (size_t index = 0; index < strongholdCount; ++index) {
                if (useFarStronghold) multiplier = 32;
                else if (xboxStronghold) multiplier = rng.nextInt(4) + 3;
                double dist = rng.nextDouble() + 1.25;
                if (!xboxStronghold && !useFarStronghold) multiplier = rng.nextInt(4) + 3;

                dist = dist * static_cast<double>(multiplier);

                p.x = (static_cast<int>(std::floor(cos(angle) * dist + 0.5)) << 4) + 8;
                p.z = (static_cast<int>(std::floor(sin(angle) * dist + 0.5)) << 4) + 8;

                p = g.locateBiome(p.x, p.z, 112, stronghold_biomes, rng, &out, mutatedBiomes);
                if (out || attempts == maxAttempts - 1) worldPositions[index] = p.toChunkPos().toBlockPos() + 4;
                angle += static_cast<double>(TWO_PI_FLOAT) / g.getStrongholdCount();
            }

            if (useExtendedAttempts) {
                if (g.getWorldGenerator() == WORLDGENERATOR::DEFAULT)
                    angle = static_cast<double>(TWO_THIRDS_PI_FLOAT) * rng.nextDouble();
                else
                    angle = static_cast<double>(TWO_PI_FLOAT) * rng.nextDouble();
            }
        }

        return worldPositions;
    }
} // namespace Placement
