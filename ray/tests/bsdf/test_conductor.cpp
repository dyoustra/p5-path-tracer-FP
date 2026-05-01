// Tests for ConductorBRDF (GitHub Issue #17)
//
// ConductorBRDF is a GGX microfacet BRDF for rough metals: f(wo, wi) =
// D(h) · G(wi, wo) · F(wo·h) / (4·|wi.z|·|wo.z|), where h = normalize(wi+wo).
// Sampling is via Heitz's visible-NDF, so pdf(wi) = D(h)·G1(wo)/(4·wo.z)
// for the sampled half-vector. Unlike the delta BSDFs, f() and pdf() are
// nonzero — the lobe is sharp but finite. Tests cover horizon early-outs,
// flags, the f/pdf identity (sample.pdf must equal pdf(sample.wi, wo)),
// reciprocity, smooth-limit collapse to mirror, and Monte Carlo energy
// conservation.
#include <gtest/gtest.h>

#include <cmath>
#include <random>

#include "constants.h"
#include "scene/bsdf.h"
#include "test_helpers.h"

namespace {
constexpr double MC_TOLERANCE = 0.02;
constexpr int MC_SAMPLE_COUNT = 100000;

const glm::dvec3 kGoldF0(1.0, 0.86, 0.57);
const glm::dvec3 kWhiteF0(1.0, 1.0, 1.0);
constexpr double kSmoothAlpha = 0.05;
constexpr double kRoughAlpha = 0.5;

// Outgoing directions in local frame. All point into the upper hemisphere
// (rough metal has no transmission lobe).
const glm::dvec3 normalIncidenceWo(0.0, 0.0, 1.0);
const glm::dvec3 obliqueWo = glm::normalize(glm::dvec3(0.4, -0.2, 0.9));
const glm::dvec3 grazingWo = glm::normalize(glm::dvec3(0.95, 0.0, 0.31));

std::mt19937 makeRng() { return std::mt19937(12345); }

glm::dvec2 uniformSample(std::mt19937& rng) {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return glm::dvec2(dist(rng), dist(rng));
}
}  // namespace

// f() must return zero when either direction is below the horizon.
// This mirrors LambertianBRDF's behavior and protects NEE callers from
// physically meaningless evaluations.
TEST(ConductorBRDF, EvaluateBelowHorizonReturnsZero) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);

    EXPECT_VEC3_NEAR(glm::dvec3(0.0),
                     brdf.f(obliqueWo, glm::dvec3(0.0, 0.0, -1.0)));
    EXPECT_VEC3_NEAR(glm::dvec3(0.0),
                     brdf.f(glm::dvec3(0.0, 0.0, -1.0), obliqueWo));
}

// Class-level flags must be Glossy | Reflection. The Glossy bit
// distinguishes microfacet BRDFs from delta-Specular ones — NEE/MIS
// can call f and pdf normally on glossy lobes.
TEST(ConductorBRDF, FlagsAreGlossyReflection) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);

    EXPECT_EQ(BxDFFlags::GlossyReflection, brdf.flags());
    EXPECT_TRUE(brdf.flags() & BxDFFlags::Glossy);
    EXPECT_TRUE(brdf.flags() & BxDFFlags::Reflection);
    EXPECT_FALSE(brdf.flags() & BxDFFlags::Specular);
    EXPECT_FALSE(brdf.flags() & BxDFFlags::Transmission);
    EXPECT_FALSE(brdf.flags() & BxDFFlags::Diffuse);
}

// Reciprocity: f(wo, wi) must equal f(wi, wo). This is a property of
// any physically valid BRDF — swapping incoming and outgoing directions
// can't change how light scatters between them.
TEST(ConductorBRDF, ReciprocityHolds) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);

    const glm::dvec3 wi = glm::normalize(glm::dvec3(0.3, 0.5, 0.8));

    EXPECT_VEC3_NEAR(brdf.f(obliqueWo, wi), brdf.f(wi, obliqueWo));
}

// At normal incidence (wo = wi = (0,0,1)), the half-vector is also
// (0,0,1), so wo·h = 1 and Schlick's F = F0 + (1-F0)·0 = F0.
// The BRDF value reduces to D · G · F0 / (4·1·1).
TEST(ConductorBRDF, FresnelMatchesF0AtNormalIncidence) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);

    const glm::dvec3 wo(0.0, 0.0, 1.0);
    const glm::dvec3 wi(0.0, 0.0, 1.0);

    // h = (0,0,1), so the GGX denominator (h.z²(α²-1)+1)² simplifies:
    // h.z²(α²-1)+1 = α², so D = α² / (π·α⁴) = 1/(π·α²).
    // At w.z = 1, G1 = 2 / (1 + sqrt(α² + (1-α²))) = 1, so G_Smith = 1.
    const double D = 1.0 / (RayConstants::PI * kRoughAlpha * kRoughAlpha);
    const double G = 1.0;
    const glm::dvec3 expected = D * G * kGoldF0 / 4.0;

    EXPECT_VEC3_NEAR(expected, brdf.f(wo, wi));
}

// sample_f must produce wi in the upper hemisphere for any wo above
// the horizon. The VNDF sampler guarantees this — every sampled
// half-vector h yields a valid reflected wi with positive z.
TEST(ConductorBRDF, SampleStaysInUpperHemisphere) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);
    auto rng = makeRng();

    for (int i = 0; i < 1000; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(obliqueWo, u);
        if (sample.pdf == 0.0) continue;  // VNDF can occasionally degenerate
        EXPECT_GT(sample.wi.z, 0.0) << "sample " << i << " went below horizon";
    }
}

// f/pdf consistency: pdf(sample.wi, wo) must equal sample.pdf — both
// paths should compute the same density for the same direction. This
// catches mismatches between the sampling Jacobian and the on-demand
// pdf evaluator.
TEST(ConductorBRDF, SamplePdfMatchesEvaluator) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);
    auto rng = makeRng();

    for (int i = 0; i < 100; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(obliqueWo, u);
        if (sample.pdf == 0.0) continue;

        const double evaluatorPdf = brdf.pdf(sample.wi, obliqueWo);
        EXPECT_NEAR(sample.pdf, evaluatorPdf, 1e-9)
            << "pdf disagreement on sample " << i;
    }
}

// f/sample consistency: sample.brdfValue must equal f(wo, sample.wi).
// sample_f populates this field by calling f internally; if the formulas
// drift apart, this test catches it.
TEST(ConductorBRDF, SampleBrdfValueMatchesEvaluator) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);
    auto rng = makeRng();

    for (int i = 0; i < 100; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(obliqueWo, u);
        if (sample.pdf == 0.0) continue;

        EXPECT_VEC3_NEAR(brdf.f(obliqueWo, sample.wi), sample.brdfValue);
    }
}

// Reflection identity: the half-vector h between sampled wi and given wo
// must reflect wo to wi. wi = 2(wo·h)h - wo. This is the geometric
// definition of microfacet reflection — easy to break if the VNDF
// stretch/unstretch math is wrong.
TEST(ConductorBRDF, SampledWiIsReflectionOfWoAcrossH) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);
    auto rng = makeRng();

    for (int i = 0; i < 50; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(obliqueWo, u);
        if (sample.pdf == 0.0) continue;

        const glm::dvec3 h = glm::normalize(sample.wi + obliqueWo);
        const glm::dvec3 expectedWi = 2.0 * glm::dot(obliqueWo, h) * h - obliqueWo;
        EXPECT_VEC3_NEAR(expectedWi, sample.wi, 1e-9);
    }
}

// Smooth limit: at very small alpha, sampled wi should cluster around
// the perfect-mirror direction. This verifies that ConductorBRDF reduces
// to SpecularBRDF behavior as roughness → 0. We check the *mean*
// deviation rather than max — GGX has a heavy tail, so even smooth
// lobes occasionally produce far-from-mirror samples.
TEST(ConductorBRDF, SmoothLimitApproachesMirrorDirection) {
    ConductorBRDF brdf(kGoldF0, kSmoothAlpha);
    auto rng = makeRng();

    const glm::dvec3 mirrorWi(-obliqueWo.x, -obliqueWo.y, obliqueWo.z);

    double deviationSum = 0.0;
    int validSamples = 0;
    for (int i = 0; i < 1000; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(obliqueWo, u);
        if (sample.pdf == 0.0) continue;
        ++validSamples;

        deviationSum += glm::length(sample.wi - mirrorWi);
    }
    ASSERT_GT(validSamples, 100);
    const double meanDeviation = deviationSum / validSamples;
    EXPECT_LT(meanDeviation, 0.15) << "smooth lobe sampled too widely on average";
}

// Monte Carlo energy conservation: averaging brdfValue * |wi.z| / pdf
// over many samples must converge to a vector with all components ≤ F0.
// This integrates ∫ f(wo, wi) cos(θ_i) dω_i, which is the directional-
// hemispherical reflectance. For a conductor it's bounded above by F0.
TEST(ConductorBRDF, MonteCarloEnergyBoundedByF0) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);
    auto rng = makeRng();

    glm::dvec3 throughputSum(0.0);
    int validSamples = 0;
    for (int i = 0; i < MC_SAMPLE_COUNT; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(obliqueWo, u);
        if (sample.pdf == 0.0) continue;
        ++validSamples;

        throughputSum += sample.brdfValue * std::abs(sample.wi.z) / sample.pdf;
    }
    ASSERT_GT(validSamples, MC_SAMPLE_COUNT / 2);
    const glm::dvec3 reflectance = throughputSum / static_cast<double>(validSamples);

    // Each component must be bounded above by F0 (energy conservation).
    EXPECT_LE(reflectance.x, kGoldF0.x + MC_TOLERANCE);
    EXPECT_LE(reflectance.y, kGoldF0.y + MC_TOLERANCE);
    EXPECT_LE(reflectance.z, kGoldF0.z + MC_TOLERANCE);
}

// White furnace: with F0 = (1,1,1), the BRDF must reflect close to all
// incoming energy. The Monte Carlo estimator should land near (1,1,1),
// minus the energy lost to Smith's *separable* G approximation
// (10-20% at α = 0.5, which is a known property — switching to
// "correlated" Smith would recover it). At low roughness energy loss
// is negligible, so we test with kSmoothAlpha for tight convergence.
TEST(ConductorBRDF, WhiteFurnaceReflectsAlmostAllEnergy) {
    ConductorBRDF brdf(kWhiteF0, kSmoothAlpha);
    auto rng = makeRng();

    glm::dvec3 throughputSum(0.0);
    int validSamples = 0;
    for (int i = 0; i < MC_SAMPLE_COUNT; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(obliqueWo, u);
        if (sample.pdf == 0.0) continue;
        ++validSamples;

        throughputSum += sample.brdfValue * std::abs(sample.wi.z) / sample.pdf;
    }
    ASSERT_GT(validSamples, MC_SAMPLE_COUNT / 2);
    const glm::dvec3 reflectance = throughputSum / static_cast<double>(validSamples);

    EXPECT_GT(reflectance.x, 0.95);
    EXPECT_GT(reflectance.y, 0.95);
    EXPECT_GT(reflectance.z, 0.95);
    EXPECT_LE(reflectance.x, 1.0 + MC_TOLERANCE);
    EXPECT_LE(reflectance.y, 1.0 + MC_TOLERANCE);
    EXPECT_LE(reflectance.z, 1.0 + MC_TOLERANCE);
}

// pdf must be zero whenever either direction is below the horizon.
// This is the "f() returns 0, so pdf should match" consistency check.
TEST(ConductorBRDF, PdfZeroBelowHorizon) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);

    const glm::dvec3 belowHorizon(0.0, 0.0, -1.0);
    EXPECT_DOUBLE_EQ(0.0, brdf.pdf(belowHorizon, obliqueWo));
    EXPECT_DOUBLE_EQ(0.0, brdf.pdf(obliqueWo, belowHorizon));
}

// Grazing wo: sample_f must remain finite. Grazing angles are where
// numerical issues live (small wo.z makes the pdf denominator small),
// so we just confirm no NaNs/infs leak out.
TEST(ConductorBRDF, GrazingWoProducesFiniteSamples) {
    ConductorBRDF brdf(kGoldF0, kRoughAlpha);
    auto rng = makeRng();

    for (int i = 0; i < 200; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(grazingWo, u);
        EXPECT_TRUE(std::isfinite(sample.wi.x));
        EXPECT_TRUE(std::isfinite(sample.wi.y));
        EXPECT_TRUE(std::isfinite(sample.wi.z));
        EXPECT_TRUE(std::isfinite(sample.pdf));
        EXPECT_TRUE(std::isfinite(sample.brdfValue.x));
        EXPECT_TRUE(std::isfinite(sample.brdfValue.y));
        EXPECT_TRUE(std::isfinite(sample.brdfValue.z));
    }
}
