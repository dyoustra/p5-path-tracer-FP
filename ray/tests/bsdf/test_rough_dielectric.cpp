// Tests for RoughDielectricBSDF (GitHub Issue #17)
//
// RoughDielectricBSDF is the microfacet generalization of DielectricBSDF:
// two glossy lobes (reflection + refraction) weighted by Fresnel, with
// half-vectors sampled from GGX VNDF. As alpha -> 0 it must collapse to
// the smooth dielectric. Lobe selection inside sample_f uses a thread-
// local RNG (since our 2-uniform interface has no spare random for the
// lobe selector), so behavior is non-deterministic — tests rely on Monte
// Carlo averages and statistical bounds rather than exact equality.
#include <gtest/gtest.h>

#include <cmath>
#include <random>

#include "constants.h"
#include "scene/bsdf.h"
#include "test_helpers.h"

namespace {
constexpr double MC_TOLERANCE = 0.03;
constexpr int MC_SAMPLE_COUNT = 100000;
constexpr double kGlassIor = 1.5;
constexpr double kSmoothAlpha = 0.05;
constexpr double kRoughAlpha = 0.3;

const glm::dvec3 kReflectance(1.0, 1.0, 1.0);
const glm::dvec3 kTransmittance(1.0, 1.0, 1.0);

const glm::dvec3 normalEnteringWo(0.0, 0.0, 1.0);
const glm::dvec3 obliqueEnteringWo = glm::normalize(glm::dvec3(0.4, -0.2, 0.9));

std::mt19937 makeRng() { return std::mt19937(12345); }

glm::dvec2 uniformSample(std::mt19937& rng) {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return glm::dvec2(dist(rng), dist(rng));
}
}  // namespace

// Class-level flags must include all three bits: Glossy (distribution),
// Reflection AND Transmission (hemisphere axis). Distinguishes from
// the delta DielectricBSDF, which carries Specular instead.
TEST(RoughDielectricBSDF, FlagsAreGlossyReflectionTransmission) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kRoughAlpha);

    EXPECT_EQ(BxDFFlags::GlossyReflectionTransmission, bsdf.flags());
    EXPECT_TRUE(bsdf.flags() & BxDFFlags::Glossy);
    EXPECT_TRUE(bsdf.flags() & BxDFFlags::Reflection);
    EXPECT_TRUE(bsdf.flags() & BxDFFlags::Transmission);
    EXPECT_FALSE(bsdf.flags() & BxDFFlags::Specular);
    EXPECT_FALSE(bsdf.flags() & BxDFFlags::Diffuse);
}

// f() must be zero when wo or wi exactly grazes the surface (z = 0).
// This catches divide-by-zero corner cases.
TEST(RoughDielectricBSDF, EvaluateAtZeroZReturnsZero) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kRoughAlpha);

    EXPECT_VEC3_NEAR(glm::dvec3(0.0),
                     bsdf.f(glm::dvec3(1.0, 0.0, 0.0), normalEnteringWo));
    EXPECT_VEC3_NEAR(glm::dvec3(0.0),
                     bsdf.f(normalEnteringWo, glm::dvec3(1.0, 0.0, 0.0)));
}

// sample_f produces directions that are valid (finite, not NaN). With
// a thread-local RNG behind lobe selection, results are non-deterministic,
// so we just verify nothing pathological leaks out.
TEST(RoughDielectricBSDF, SamplesAreFinite) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kRoughAlpha);
    auto rng = makeRng();

    for (int i = 0; i < 500; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, u);
        if (sample.pdf == 0.0) continue;
        EXPECT_TRUE(std::isfinite(sample.wi.x));
        EXPECT_TRUE(std::isfinite(sample.wi.y));
        EXPECT_TRUE(std::isfinite(sample.wi.z));
        EXPECT_TRUE(std::isfinite(sample.pdf));
        EXPECT_GT(sample.pdf, 0.0);
        EXPECT_TRUE(std::isfinite(sample.brdfValue.x));
    }
}

// Reflection samples must stay on wo's side of the surface; transmission
// samples must end up on the opposite side. The flag in BSDFSample tells
// us which lobe was picked.
TEST(RoughDielectricBSDF, ReflectionSampleStaysOnWoSide_TransmissionFlips) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kRoughAlpha);
    auto rng = makeRng();

    int reflectCount = 0, transmitCount = 0;
    for (int i = 0; i < 1000; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, u);
        if (sample.pdf == 0.0) continue;

        if (sample.flags & BxDFFlags::Reflection) {
            EXPECT_GT(sample.wi.z, 0.0);
            ++reflectCount;
        } else if (sample.flags & BxDFFlags::Transmission) {
            EXPECT_LT(sample.wi.z, 0.0);
            ++transmitCount;
        }
    }
    // Both lobes should fire at least sometimes (Fresnel for entering glass
    // at oblique angle ≈ 0.05, so transmission dominates but reflection
    // should hit ~5% of samples).
    EXPECT_GT(reflectCount, 10);
    EXPECT_GT(transmitCount, 10);
}

// Inside-the-glass case: wo.z < 0 means the ray is exiting the dielectric.
// At grazing angles past the critical angle, TIR forces all samples into
// reflection — none should transmit. ior=1.5 critical angle ≈ 41.8°.
TEST(RoughDielectricBSDF, InsideGlassPastCriticalAngleAlwaysReflects) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kRoughAlpha);
    auto rng = makeRng();

    // wo.z = -0.31 → angle from normal ≈ 72°, well past critical 41.8°
    const glm::dvec3 tirWo = glm::normalize(glm::dvec3(0.95, 0.05, -0.31));

    int validSamples = 0;
    int reflectSamples = 0;
    for (int i = 0; i < 500; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = bsdf.sample_f(tirWo, u);
        if (sample.pdf == 0.0) continue;
        ++validSamples;
        if (sample.flags & BxDFFlags::Reflection) {
            EXPECT_LT(sample.wi.z, 0.0) << "TIR reflection must stay inside glass";
            ++reflectSamples;
        }
    }
    ASSERT_GT(validSamples, 100);
    // Most samples should be reflections (TIR + a small Fresnel R component).
    EXPECT_GT(reflectSamples * 1.0 / validSamples, 0.5);
}

// Energy conservation via Monte Carlo. With kr = kt = 1, the BSDF is a
// "white" rough glass — total energy reflected + transmitted should be
// close to 1 (modulo Smith G energy loss).
TEST(RoughDielectricBSDF, EnergyConservationMonteCarlo) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kRoughAlpha);
    auto rng = makeRng();

    glm::dvec3 throughputSum(0.0);
    int validSamples = 0;
    for (int i = 0; i < MC_SAMPLE_COUNT; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, u);
        if (sample.pdf == 0.0) continue;
        ++validSamples;
        throughputSum += sample.brdfValue * std::abs(sample.wi.z) / sample.pdf;
    }
    ASSERT_GT(validSamples, MC_SAMPLE_COUNT / 2);
    const glm::dvec3 totalReflectance = throughputSum / static_cast<double>(validSamples);

    // Energy must not exceed kr+kt = 2 (cap), and shouldn't lose more than
    // ~25% to Smith separability. Lower bound is loose because rough glass
    // has more directional variance than rough metal.
    EXPECT_LE(totalReflectance.x, 1.0 + MC_TOLERANCE);
    EXPECT_LE(totalReflectance.y, 1.0 + MC_TOLERANCE);
    EXPECT_LE(totalReflectance.z, 1.0 + MC_TOLERANCE);
    EXPECT_GT(totalReflectance.x, 0.7);
}

// Fresnel split sanity: at near-normal incidence, R ≈ 0.04 (Schlick's R0
// for ior=1.5), so transmission should be picked ~96% of the time.
// We sample many times and check the empirical lobe-selection ratio.
TEST(RoughDielectricBSDF, NearNormalIncidenceMostlyTransmits) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kRoughAlpha);
    auto rng = makeRng();

    int reflectCount = 0, transmitCount = 0;
    for (int i = 0; i < 5000; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = bsdf.sample_f(normalEnteringWo, u);
        if (sample.pdf == 0.0) continue;
        if (sample.flags & BxDFFlags::Reflection) ++reflectCount;
        if (sample.flags & BxDFFlags::Transmission) ++transmitCount;
    }
    const int total = reflectCount + transmitCount;
    ASSERT_GT(total, 1000);
    const double reflectRatio = static_cast<double>(reflectCount) / total;
    // Fresnel R0 = 0.04, so reflect ratio should be ~4% with some noise.
    EXPECT_LT(reflectRatio, 0.10);
    EXPECT_GT(reflectRatio, 0.01);
}

// Smooth limit: at very small alpha, transmission lobe samples should
// cluster around the perfect Snell direction. Verifies ConductorBRDF-
// style "lobe collapses to delta as alpha -> 0" for the transmission
// lobe specifically.
TEST(RoughDielectricBSDF, SmoothTransmissionApproachesSnellDirection) {
    RoughDielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor, kSmoothAlpha);
    auto rng = makeRng();

    // Snell direction for obliqueEnteringWo (entering air -> glass)
    const double etaRatio = 1.0 / kGlassIor;
    const double cosTheta = obliqueEnteringWo.z;
    const double sinThetaSq = 1.0 - cosTheta * cosTheta;
    const double sinThetaTSq = etaRatio * etaRatio * sinThetaSq;
    const double cosThetaT = -std::sqrt(1.0 - sinThetaTSq);  // negative: into glass
    const glm::dvec3 snellWi(-etaRatio * obliqueEnteringWo.x,
                             -etaRatio * obliqueEnteringWo.y,
                             cosThetaT);

    double deviationSum = 0.0;
    int transmissionSamples = 0;
    for (int i = 0; i < 1000; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, u);
        if (sample.pdf == 0.0 || !(sample.flags & BxDFFlags::Transmission)) continue;
        ++transmissionSamples;
        deviationSum += glm::length(sample.wi - snellWi);
    }
    ASSERT_GT(transmissionSamples, 100);
    const double meanDeviation = deviationSum / transmissionSamples;
    EXPECT_LT(meanDeviation, 0.15) << "smooth transmission lobe sampled too widely";
}
