// Tests for LambertianBRDF (GitHub Issue #4)
//
// Lambertian is the simplest BRDF: f(wo, wi) = kd / π for any wi in the
// upper hemisphere, zero elsewhere. The sampling distribution is
// cosine-weighted, so pdf(wi) = cos(theta) / π. These tests verify all of
// that, plus the Monte Carlo identity that proves f and pdf agree:
// the estimator (f * cos / pdf), averaged over many samples, must
// converge to the surface albedo kd.
#include <gtest/gtest.h>

#include <random>

#include "constants.h"
#include "scene/bsdf.h"
#include "test_helpers.h"

namespace {
constexpr double MC_TOLERANCE = 0.01;
constexpr int MC_SAMPLE_COUNT = 100000;

std::mt19937 makeRng() { return std::mt19937(12345); }

glm::dvec2 uniformSample(std::mt19937& rng) {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return glm::dvec2(dist(rng), dist(rng));
}
}  // namespace

// f() returns kd / π for any pair of upper-hemisphere directions.
TEST(LambertianBRDF, EvaluateInsideHemisphereReturnsKdOverPi) {
    const glm::dvec3 kd(0.6, 0.4, 0.2);
    LambertianBRDF brdf(kd);

    const glm::dvec3 wo(0.0, 0.0, 1.0);
    const glm::dvec3 wi(0.0, 0.0, 1.0);

    EXPECT_VEC3_NEAR(kd * RayConstants::INV_PI, brdf.f(wo, wi));
}

// f() must return zero when wi points into the surface; otherwise NEE
// would happily report reflection from a light positioned behind the
// surface.
TEST(LambertianBRDF, EvaluateBelowHorizonReturnsZero) {
    LambertianBRDF brdf(glm::dvec3(0.5));
    const glm::dvec3 wo(0.0, 0.0, 1.0);
    const glm::dvec3 wiDown(0.0, 0.0, -1.0);

    EXPECT_VEC3_NEAR(glm::dvec3(0.0), brdf.f(wo, wiDown));
}

// Cosine-weighted sampling cannot produce directions below the surface,
// and the sample's reported pdf and brdf value must match the standalone
// pdf() and f() queries — three different code paths that have to agree.
TEST(LambertianBRDF, SampleAgreesWithEvaluateAndPdf) {
    const glm::dvec3 kd(0.7, 0.3, 0.1);
    LambertianBRDF brdf(kd);
    const glm::dvec3 wo(0.0, 0.0, 1.0);
    auto rng = makeRng();

    for (int trial = 0; trial < 1000; ++trial) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(wo, u);

        EXPECT_GT(sample.wi.z, 0.0);
        EXPECT_NEAR(sample.wi.z * RayConstants::INV_PI, sample.pdf, TEST_EPSILON);
        EXPECT_VEC3_NEAR(brdf.f(wo, sample.wi), sample.brdfValue);
        EXPECT_NEAR(brdf.pdf(sample.wi, wo), sample.pdf, TEST_EPSILON);
        EXPECT_EQ(BxDFFlags::DiffuseReflection, sample.flags);
    }
}

// Monte Carlo integral of f * cos / pdf over the hemisphere must
// converge to the albedo kd. This single check covers the whole
// sampling/eval/pdf triangle: if any of the three pieces is wrong by a
// constant factor, this average will not land on kd.
TEST(LambertianBRDF, EnergyIntegralConvergesToAlbedo) {
    const glm::dvec3 kd(0.5, 0.25, 0.75);
    LambertianBRDF brdf(kd);
    const glm::dvec3 wo(0.0, 0.0, 1.0);
    auto rng = makeRng();

    glm::dvec3 estimator(0.0);
    for (int i = 0; i < MC_SAMPLE_COUNT; ++i) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(wo, u);
        estimator += sample.brdfValue * sample.wi.z / sample.pdf;
    }
    estimator /= static_cast<double>(MC_SAMPLE_COUNT);

    EXPECT_VEC3_NEAR(kd, estimator, MC_TOLERANCE);
}

// Lambertian's flag must include both axes: distribution (Diffuse) and
// hemisphere (Reflection). NEE later checks the Reflection bit to skip
// directions on the wrong side, so dropping it would silently break
// downstream consumers.
TEST(LambertianBRDF, FlagsAreDiffuseReflection) {
    LambertianBRDF brdf(glm::dvec3(0.5));
    EXPECT_EQ(BxDFFlags::DiffuseReflection, brdf.flags());
    EXPECT_TRUE(brdf.flags() & BxDFFlags::Diffuse);
    EXPECT_TRUE(brdf.flags() & BxDFFlags::Reflection);
    EXPECT_FALSE(brdf.flags() & BxDFFlags::Specular);
    EXPECT_FALSE(brdf.flags() & BxDFFlags::Transmission);
}
