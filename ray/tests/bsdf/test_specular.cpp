// Tests for SpecularBRDF (GitHub Issue #4)
//
// SpecularBRDF is a delta lobe: it concentrates all reflection into a
// single direction (mirror across the normal). By convention, f() and
// pdf() both return zero for any direction pair — the actual BRDF value
// is reported only inside sample_f, with pdf = 1 and brdfValue scaled
// by 1/|cos θ| so that the rendering-equation product
// (Li * f * cos / pdf) collapses cleanly to (Li * kr).
#include <gtest/gtest.h>

#include <random>

#include "constants.h"
#include "scene/bsdf.h"
#include "test_helpers.h"

namespace {
std::mt19937 makeRng() { return std::mt19937(54321); }

glm::dvec2 uniformSample(std::mt19937& rng) {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return glm::dvec2(dist(rng), dist(rng));
}

// A few non-trivial outgoing directions to exercise the mirror formula
// at different incidence angles.
const glm::dvec3 obliqueWo = glm::normalize(glm::dvec3(0.4, -0.2, 0.9));
const glm::dvec3 grazingWo = glm::normalize(glm::dvec3(0.95, 0.0, 0.31));
const glm::dvec3 normalWo(0.0, 0.0, 1.0);
}  // namespace

// f() must return zero for any direction pair. The "real" value lives
// only inside sample_f's BSDFSample — querying f standalone for a delta
// lobe is meaningless because the chance of hitting the exact mirror
// direction has measure zero.
TEST(SpecularBRDF, EvaluateAlwaysZero) {
    const glm::dvec3 kr(0.9, 0.8, 0.7);
    SpecularBRDF brdf(kr);

    const glm::dvec3 mirrorOfNormal(0.0, 0.0, 1.0);
    EXPECT_VEC3_NEAR(glm::dvec3(0.0), brdf.f(normalWo, mirrorOfNormal));
    EXPECT_VEC3_NEAR(glm::dvec3(0.0), brdf.f(obliqueWo, glm::dvec3(-obliqueWo.x, -obliqueWo.y, obliqueWo.z)));
    EXPECT_VEC3_NEAR(glm::dvec3(0.0), brdf.f(obliqueWo, glm::dvec3(0.0, 0.0, 1.0)));
}

// pdf() must return zero for any direction pair, same reasoning as f().
TEST(SpecularBRDF, PdfAlwaysZero) {
    SpecularBRDF brdf(glm::dvec3(0.5));

    const glm::dvec3 mirrorOfOblique(-obliqueWo.x, -obliqueWo.y, obliqueWo.z);
    EXPECT_DOUBLE_EQ(0.0, brdf.pdf(mirrorOfOblique, obliqueWo));
    EXPECT_DOUBLE_EQ(0.0, brdf.pdf(glm::dvec3(0.0, 0.0, 1.0), normalWo));
    EXPECT_DOUBLE_EQ(0.0, brdf.pdf(glm::dvec3(0.5, 0.5, 0.707), obliqueWo));
}

// sample_f must reflect across the local normal: keep z, flip x and y.
// The result is fully determined by wo — u is ignored.
TEST(SpecularBRDF, SampleProducesMirrorReflection) {
    SpecularBRDF brdf(glm::dvec3(0.6));
    auto rng = makeRng();

    for (const glm::dvec3& wo : {normalWo, obliqueWo, grazingWo}) {
        const glm::dvec2 u = uniformSample(rng);
        const BSDFSample sample = brdf.sample_f(wo, u);

        const glm::dvec3 expected(-wo.x, -wo.y, wo.z);
        EXPECT_VEC3_NEAR(expected, sample.wi);
    }
}

// The sampled direction must be independent of u — a perfect mirror has
// only one valid wi for a given wo, so different random pairs must
// produce identical samples.
TEST(SpecularBRDF, SampleIsDeterministicInU) {
    SpecularBRDF brdf(glm::dvec3(0.5, 0.6, 0.7));

    const BSDFSample a = brdf.sample_f(obliqueWo, glm::dvec2(0.1, 0.9));
    const BSDFSample b = brdf.sample_f(obliqueWo, glm::dvec2(0.7, 0.3));

    EXPECT_VEC3_NEAR(a.wi, b.wi);
    EXPECT_VEC3_NEAR(a.brdfValue, b.brdfValue);
    EXPECT_DOUBLE_EQ(a.pdf, b.pdf);
}

// pdf must be exactly 1, and brdfValue must be kr / |cos θ|. This is the
// bookkeeping convention that makes the bounce equation collapse cleanly
// — verified by the energy test below.
TEST(SpecularBRDF, SamplePdfIsOneAndBrdfScaledByInverseCos) {
    const glm::dvec3 kr(0.9, 0.5, 0.2);
    SpecularBRDF brdf(kr);

    const BSDFSample sample = brdf.sample_f(obliqueWo, glm::dvec2(0.0, 0.0));

    EXPECT_DOUBLE_EQ(1.0, sample.pdf);
    EXPECT_VEC3_NEAR(kr / std::abs(sample.wi.z), sample.brdfValue);
}

// The whole point of the 1/|cos θ| factor: (brdfValue * cos / pdf) must
// equal kr exactly, regardless of incidence angle. If sample_f is wrong
// by any constant factor, this product won't land on kr.
TEST(SpecularBRDF, EnergyIdentityCollapsesToKr) {
    const glm::dvec3 kr(0.85, 0.7, 0.55);
    SpecularBRDF brdf(kr);

    for (const glm::dvec3& wo : {normalWo, obliqueWo, grazingWo}) {
        const BSDFSample sample = brdf.sample_f(wo, glm::dvec2(0.5, 0.5));
        const glm::dvec3 throughput = sample.brdfValue * std::abs(sample.wi.z) / sample.pdf;
        EXPECT_VEC3_NEAR(kr, throughput);
    }
}

// SpecularReflection must include both axes: distribution (Specular)
// and hemisphere (Reflection). NEE checks the Specular bit to skip
// delta lobes; dropping it would cause wasted samples on impossible
// direct-lighting connections.
TEST(SpecularBRDF, FlagsAreSpecularReflection) {
    SpecularBRDF brdf(glm::dvec3(0.5));

    EXPECT_EQ(BxDFFlags::SpecularReflection, brdf.flags());
    EXPECT_TRUE(brdf.flags() & BxDFFlags::Specular);
    EXPECT_TRUE(brdf.flags() & BxDFFlags::Reflection);
    EXPECT_FALSE(brdf.flags() & BxDFFlags::Diffuse);
    EXPECT_FALSE(brdf.flags() & BxDFFlags::Transmission);
}
