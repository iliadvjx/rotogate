#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "core/Euclid.h"
#include "core/ParamDefs.h"
#include "core/Presets.h"
#include <set>
#include <string>

using namespace rotogate;

TEST_CASE("ParamDefs table integrity", "[core]")
{
    const auto& defs = getParamDefs();
    REQUIRE(defs.size() >= 100);

    std::set<std::string> ids;
    EngineParams p;
    for (const auto& def : defs)
    {
        REQUIRE(def.id != nullptr);
        REQUIRE(def.name != nullptr);
        REQUIRE(def.getter != nullptr);
        REQUIRE(def.setter != nullptr);
        REQUIRE(ids.insert(def.id).second); // unique IDs
        REQUIRE(def.minVal <= def.defaultVal);
        REQUIRE(def.defaultVal <= def.maxVal);

        float val = 0.0f;
        REQUIRE(getParamById(p, def.id, val));
        REQUIRE(val == Catch::Approx(def.defaultVal).margin(1e-5f));
    }

    // Verify key spec IDs exist
    REQUIRE(findParamDef("les_speed_mode") != nullptr);
    REQUIRE(findParamDef("seq_step_01") != nullptr);
    REQUIRE(findParamDef("seq_step_32") != nullptr);
    REQUIRE(findParamDef("far_phaser_depth") != nullptr);
    REQUIRE(findParamDef("thr_lookahead_ms") != nullptr);
    REQUIRE(findParamDef("oversampling") != nullptr);
}

TEST_CASE("Factory presets valid and apply cleanly", "[core]")
{
    REQUIRE(getNumFactoryPresets() == 10);
    for (int i = 0; i < getNumFactoryPresets(); ++i)
    {
        const auto& preset = getFactoryPresets()[static_cast<size_t>(i)];
        for (const auto& ov : preset.overrides)
            REQUIRE(findParamDef(ov.paramId) != nullptr);
        auto params = buildPresetParams(i);
        (void)params;
    }
    REQUIRE(findFactoryPreset("Sum Pulse A (starting point)") != nullptr);
    REQUIRE(findFactoryPreset("Farfisa Sphere") != nullptr);
}

TEST_CASE("T10: Euclid patterns and rotations", "[T10][euclid]")
{
    auto checkCase = [](int hits, int steps, const std::vector<int>& expected0) {
        const auto p0 = generateEuclidPattern(hits, steps, 0);
        int count = 0;
        for (int i = 0; i < steps; ++i)
        {
            count += p0[static_cast<size_t>(i)];
            REQUIRE(p0[static_cast<size_t>(i)] == expected0[static_cast<size_t>(i)]);
        }
        REQUIRE(count == hits);

        // Check all rotations 0..steps
        for (int r = 0; r <= steps; ++r)
        {
            const auto pr = generateEuclidPattern(hits, steps, r);
            int rc = 0;
            for (int i = 0; i < steps; ++i)
            {
                rc += pr[static_cast<size_t>(i)];
                const int src = ((i - r) % steps + steps) % steps;
                REQUIRE(pr[static_cast<size_t>(i)] == expected0[static_cast<size_t>(src)]);
            }
            REQUIRE(rc == hits);
        }
    };

    // Bresenham canonical E(k,n): ((i*k)%n) < k
    checkCase(3, 8,  { 1,0,0,1,0,0,1,0 });
    checkCase(5, 16, { 1,0,0,0,1,0,0,1,0,0,1,0,0,1,0,0 });
    checkCase(7, 12, { 1,0,1,0,1,0,1,1,0,1,0,1 });
    // Note: verify (7,12) counts
    const auto p7_12 = generateEuclidPattern(7, 12, 0);
    int c7 = 0;
    for (int i = 0; i < 12; ++i) c7 += p7_12[static_cast<size_t>(i)];
    REQUIRE(c7 == 7);

    // Edge cases
    const auto pZero = generateEuclidPattern(0, 16, 0);
    for (int i = 0; i < 16; ++i) REQUIRE(pZero[static_cast<size_t>(i)] == 0);
    const auto pFull = generateEuclidPattern(16, 16, 3);
    for (int i = 0; i < 16; ++i) REQUIRE(pFull[static_cast<size_t>(i)] == 1);
}
