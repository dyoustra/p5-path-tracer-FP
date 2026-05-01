// Tests for DielectricBSDF (GitHub Issue #4)
//
// DielectricBSDF bundles two delta lobes — specular reflection and
// specular transmission — and uses the Fresnel reflectance F as both
// the energy split and the lobe-selection probability. f() and pdf()
// always return zero (delta convention); the per-sample BRDF value and
// pdf are reported only inside sample_f. Reflection branch returns
// pdf = F; transmission branch returns pdf = 1 - F. TIR forces F = 1
// so the transmission lobe is suppressed.
#include <gtest/gtest.h>

#include <cmath>
#include <random>

#include "constants.h"
#include "scene/bsdf.h"
#include "test_helpers.h"

namespace {
constexpr double kGlassIor = 1.5;
const glm::dvec3 kReflectance(0.9, 0.85, 0.8);
const glm::dvec3 kTransmittance(0.95, 0.9, 0.85);

// Outgoing directions in local frame. Positive z = ray came from outside
// the dielectric (entering); negative z = ray came from inside (exiting).
const glm::dvec3 normalIncidenceWo(0.0, 0.0, 1.0);
const glm::dvec3 obliqueEnteringWo = glm::normalize(glm::dvec3(0.4, -0.2, 0.9));
const glm::dvec3 grazingEnteringWo = glm::normalize(glm::dvec3(0.95, 0.0, 0.31));

// Inside the dielectric, looking out. For ior = 1.5, anything past
// ~41.8 degrees from the normal will trigger TIR.
const glm::dvec3 shallowExitingWo = glm::normalize(glm::dvec3(0.2, 0.1, -0.97));
const glm::dvec3 tirExitingWo = glm::normalize(glm::dvec3(0.95, 0.05, -0.31));
}  // namespace

// f() must return zero for any direction pair. Both lobes are deltas;
// the only nonzero values live inside sample_f's BSDFSample.
TEST(DielectricBSDF, EvaluateAlwaysZero) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    EXPECT_VEC3_NEAR(glm::dvec3(0.0), bsdf.f(normalIncidenceWo, glm::dvec3(0.0, 0.0, 1.0)));
    EXPECT_VEC3_NEAR(glm::dvec3(0.0), bsdf.f(obliqueEnteringWo, glm::dvec3(-0.4, 0.2, 0.9)));
    EXPECT_VEC3_NEAR(glm::dvec3(0.0), bsdf.f(obliqueEnteringWo, glm::dvec3(0.0, 0.0, -1.0)));
}

// pdf() must return zero for any direction pair. Same delta-lobe reasoning
// — density at a single direction in continuous space has measure zero.
TEST(DielectricBSDF, PdfAlwaysZero) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    EXPECT_DOUBLE_EQ(0.0, bsdf.pdf(glm::dvec3(0.0, 0.0, 1.0), normalIncidenceWo));
    EXPECT_DOUBLE_EQ(0.0, bsdf.pdf(glm::dvec3(-0.4, 0.2, 0.9), obliqueEnteringWo));
    EXPECT_DOUBLE_EQ(0.0, bsdf.pdf(glm::dvec3(0.5, 0.5, -0.707), shallowExitingWo));
}

// Class-level flags must include all three bits: Specular (distribution),
// Reflection AND Transmission (hemisphere). NEE checks Specular to skip
// delta lobes; the renderer can also tell at a glance that this BSDF can
// produce both reflected and transmitted samples.
TEST(DielectricBSDF, FlagsAreSpecularReflectionTransmission) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    EXPECT_EQ(BxDFFlags::SpecularReflectionTransmission, bsdf.flags());
    EXPECT_TRUE(bsdf.flags() & BxDFFlags::Specular);
    EXPECT_TRUE(bsdf.flags() & BxDFFlags::Reflection);
    EXPECT_TRUE(bsdf.flags() & BxDFFlags::Transmission);
    EXPECT_FALSE(bsdf.flags() & BxDFFlags::Diffuse);
}

// At normal incidence on glass (ior=1.5), Schlick's R0 = ((1-1.5)/(1+1.5))^2
// = 0.04. The reflection lobe's pdf carries this value. Choosing u.x = 0
// guarantees we hit the reflection branch (since 0 < 0.04).
TEST(DielectricBSDF, NormalIncidenceFresnelMatchesSchlickR0) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    const BSDFSample sample = bsdf.sample_f(normalIncidenceWo, glm::dvec2(0.0, 0.0));

    EXPECT_TRUE(sample.flags & BxDFFlags::Reflection);
    EXPECT_NEAR(0.04, sample.pdf, 1e-9);
}

// At grazing incidence, Fresnel approaches 1 — almost all energy reflects.
// Schlick is dominated by (1-cos)^5, so we need cos very close to 0
// (near-90-degree incidence) for F to climb above ~0.7.
TEST(DielectricBSDF, GrazingFresnelApproachesOne) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);
    const glm::dvec3 trulyGrazingWo = glm::normalize(glm::dvec3(0.999, 0.0, 0.045));

    const BSDFSample sample = bsdf.sample_f(trulyGrazingWo, glm::dvec2(0.0, 0.0));

    EXPECT_TRUE(sample.flags & BxDFFlags::Reflection);
    EXPECT_GT(sample.pdf, 0.7);
    EXPECT_LE(sample.pdf, 1.0);
}

// When TIR triggers, the BSDF must force fresnelReflectance = 1 so that
// every sample (regardless of u.x) goes down the reflection branch.
// Without this guard, picking u.x close to 1 would try to refract and
// produce a NaN from sqrt(negative).
TEST(DielectricBSDF, TirForcesAllReflectionRegardlessOfU) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    for (double u : {0.0, 0.25, 0.5, 0.75, 0.999}) {
        const BSDFSample sample = bsdf.sample_f(tirExitingWo, glm::dvec2(u, 0.5));
        EXPECT_TRUE(sample.flags & BxDFFlags::Reflection)
            << "Expected reflection branch for TIR with u.x = " << u;
        EXPECT_DOUBLE_EQ(1.0, sample.pdf);
        EXPECT_TRUE(std::isfinite(sample.wi.x));
        EXPECT_TRUE(std::isfinite(sample.wi.y));
        EXPECT_TRUE(std::isfinite(sample.wi.z));
    }
}

// Reflection branch must mirror across the local normal (keep z, flip x/y).
// u.x = 0 guarantees we take this branch since 0 < F always.
TEST(DielectricBSDF, ReflectionBranchProducesMirrorDirection) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    for (const glm::dvec3& wo : {normalIncidenceWo, obliqueEnteringWo, grazingEnteringWo}) {
        const BSDFSample sample = bsdf.sample_f(wo, glm::dvec2(0.0, 0.0));

        EXPECT_TRUE(sample.flags & BxDFFlags::Reflection);
        EXPECT_VEC3_NEAR(glm::dvec3(-wo.x, -wo.y, wo.z), sample.wi);
    }
}

// Transmission branch must obey Snell's law: eta_i * sin_i = eta_t * sin_t.
// We pick u.x = 0.999 to make sure we don't accidentally end up in the
// reflection branch (F < 0.999 for all non-grazing entering rays).
TEST(DielectricBSDF, TransmissionBranchObeysSnellsLaw) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, glm::dvec2(0.999, 0.5));
    ASSERT_TRUE(sample.flags & BxDFFlags::Transmission)
        << "Test assumes transmission branch was selected";

    const double sinIncident = std::sqrt(1.0 - obliqueEnteringWo.z * obliqueEnteringWo.z);
    const double sinTransmitted = std::sqrt(1.0 - sample.wi.z * sample.wi.z);
    EXPECT_NEAR(1.0 * sinIncident, kGlassIor * sinTransmitted, 1e-9);
}

// Entering rays (wo.z > 0) must produce transmitted directions on the
// opposite side (wi.z < 0). This is the sign-flip in sample_f that catches
// people the most often.
TEST(DielectricBSDF, EnteringTransmissionFlipsZSign) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, glm::dvec2(0.999, 0.5));
    ASSERT_TRUE(sample.flags & BxDFFlags::Transmission);

    EXPECT_GT(obliqueEnteringWo.z, 0.0);
    EXPECT_LT(sample.wi.z, 0.0);
}

// Exiting rays (wo.z < 0) at non-TIR angles must produce transmitted
// directions on the opposite side (wi.z > 0). Combined with the previous
// test, this verifies the entering/exiting sign flip both ways.
TEST(DielectricBSDF, ExitingTransmissionFlipsZSign) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    const BSDFSample sample = bsdf.sample_f(shallowExitingWo, glm::dvec2(0.999, 0.5));
    ASSERT_TRUE(sample.flags & BxDFFlags::Transmission);

    EXPECT_LT(shallowExitingWo.z, 0.0);
    EXPECT_GT(sample.wi.z, 0.0);
}

// Reflection branch energy identity: brdfValue * |cos θ| / pdf must equal
// the fresnel-weighted reflectance F * kr. The 1/|cos θ| in brdfValue and
// the F in pdf both cancel correctly.
TEST(DielectricBSDF, ReflectionBranchEnergyIdentity) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, glm::dvec2(0.0, 0.0));
    ASSERT_TRUE(sample.flags & BxDFFlags::Reflection);

    const glm::dvec3 throughput = sample.brdfValue * std::abs(sample.wi.z) / sample.pdf;
    EXPECT_VEC3_NEAR(kReflectance, throughput);
}

// Transmission branch energy identity: brdfValue * |cos θ| / pdf must
// equal kt. Same cancellation argument as the reflection case, but with
// the (1-F) weighting in pdf.
TEST(DielectricBSDF, TransmissionBranchEnergyIdentity) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    const BSDFSample sample = bsdf.sample_f(obliqueEnteringWo, glm::dvec2(0.999, 0.5));
    ASSERT_TRUE(sample.flags & BxDFFlags::Transmission);

    const glm::dvec3 throughput = sample.brdfValue * std::abs(sample.wi.z) / sample.pdf;
    EXPECT_VEC3_NEAR(kTransmittance, throughput);
}

// Lobe selection must be a strict threshold: u.x < F → reflection,
// u.x >= F → transmission. We sweep u.x near the boundary and check
// that the branch flips at the right point. This catches off-by-one
// or wrong-comparison bugs in the if-statement.
TEST(DielectricBSDF, LobeSelectionThresholdedByFresnel) {
    DielectricBSDF bsdf(kReflectance, kTransmittance, kGlassIor);

    // First, recover F by sampling the reflection branch with u.x = 0.
    const double fresnelReflectance =
        bsdf.sample_f(obliqueEnteringWo, glm::dvec2(0.0, 0.0)).pdf;
    ASSERT_GT(fresnelReflectance, 0.0);
    ASSERT_LT(fresnelReflectance, 1.0);

    // Just below threshold: must pick reflection.
    const BSDFSample below = bsdf.sample_f(obliqueEnteringWo,
                                           glm::dvec2(fresnelReflectance * 0.5, 0.5));
    EXPECT_TRUE(below.flags & BxDFFlags::Reflection);

    // Just above threshold: must pick transmission.
    const BSDFSample above = bsdf.sample_f(obliqueEnteringWo,
                                           glm::dvec2(fresnelReflectance + 0.01, 0.5));
    EXPECT_TRUE(above.flags & BxDFFlags::Transmission);
}
