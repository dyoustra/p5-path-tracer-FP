// Tests for Cone::intersectLocal()
// Cone: base at z=0, tip toward z=height
#include <gtest/gtest.h>
#include "test_helpers.h"
#include "SceneObjects/Cone.h"

class ConeTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
        material = make_diffuse_material();
    }

    // Default cone: height=1, base radius=1, top radius=0 (pointed)
    std::unique_ptr<Cone> makePointedCone() {
        // Cone(scene, mat, height, b_radius, t_radius, capped)
        return std::make_unique<Cone>(scene.get(), &material,
                                      1.0,   // height
                                      1.0,   // bottom radius
                                      0.0,   // top radius (pointed)
                                      true); // capped
    }

    // Truncated cone: height=1, base radius=1, top radius=0.5
    std::unique_ptr<Cone> makeTruncatedCone() {
        return std::make_unique<Cone>(scene.get(), &material,
                                      1.0,   // height
                                      1.0,   // bottom radius
                                      0.5,   // top radius
                                      true); // capped
    }

    std::unique_ptr<Scene> scene;
    Material material;
};

// Test: Ray hits body of pointed cone from side
TEST_F(ConeTest, RayHitsPointedConeBody) {
    auto cone = makePointedCone();

    // Ray from side at mid-height (z=0.5, radius should be 0.5)
    ray r = make_ray(glm::dvec3(-5, 0, 0.5), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(cone->intersectLocal(r, i));

    // Hit point should be on cone surface
    glm::dvec3 hit = r.at(i.getT());
    EXPECT_GT(i.getT(), 0);
}

// Test: Ray hits base cap
TEST_F(ConeTest, RayHitsBaseCap) {
    auto cone = makePointedCone();

    // Ray from below pointing up, inside base radius
    ray r = make_ray(glm::dvec3(0.5, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(cone->intersectLocal(r, i));
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);  // Hits at z=0

    // Normal should point down
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, -1), i.getN());
}

// Test: Ray hits truncated cone top cap
TEST_F(ConeTest, RayHitsTopCap) {
    auto cone = makeTruncatedCone();

    // Ray from above pointing down, inside top radius
    ray r = make_ray(glm::dvec3(0.25, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(cone->intersectLocal(r, i));
    EXPECT_NEAR(4.0, i.getT(), TEST_EPSILON);  // Hits at z=1

    // Normal should point up
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, 1), i.getN());
}

// Test: Ray misses cone
TEST_F(ConeTest, RayMissesCone) {
    auto cone = makePointedCone();

    // Ray parallel but outside
    ray r = make_ray(glm::dvec3(3, 0, 0.5), glm::dvec3(0, 1, 0));
    isect i;

    EXPECT_FALSE(cone->intersectLocal(r, i));
}

// Test: Ray misses pointed top (outside radius at that height)
TEST_F(ConeTest, RayMissesPointedTop) {
    auto cone = makePointedCone();

    // Ray at z=0.9 where radius is 0.1, but ray is at x=0.5
    ray r = make_ray(glm::dvec3(0.5, -5, 0.9), glm::dvec3(0, 1, 0));
    isect i;

    EXPECT_FALSE(cone->intersectLocal(r, i));
}

// Test: Cone body normal
TEST_F(ConeTest, ConeBodyNormal) {
    auto cone = makePointedCone();

    ray r = make_ray(glm::dvec3(-5, 0, 0.2), glm::dvec3(1, 0, 0));
    isect i;

    if (cone->intersectLocal(r, i)) {
        // Normal should be normalized
        EXPECT_NEAR(1.0, glm::length(i.getN()), TEST_EPSILON);
    }
}

// Test: Ray through cone axis (should hit caps or body)
TEST_F(ConeTest, RayAlongAxis) {
    auto cone = makeTruncatedCone();

    // Ray along Z axis from below
    ray r = make_ray(glm::dvec3(0, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(cone->intersectLocal(r, i));
    // Should hit bottom cap at z=0
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);
}

// Test: Ray hits at base edge
TEST_F(ConeTest, RayHitsBaseEdge) {
    auto cone = makePointedCone();

    // Ray aimed at base edge (x=1, z=0)
    ray r = make_ray(glm::dvec3(1, -5, 0), glm::dvec3(0, 1, 0));
    isect i;

    ASSERT_TRUE(cone->intersectLocal(r, i));
}

// Test: Truncated cone - varying radius
TEST_F(ConeTest, TruncatedConeVaryingRadius) {
    auto cone = makeTruncatedCone();

    // At z=0, radius=1. At z=1, radius=0.5
    // Linear interpolation: radius at z = 1 - 0.5*z

    // Ray at z=0.5 where radius should be 0.75
    ray r = make_ray(glm::dvec3(-5, 0, 0.5), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(cone->intersectLocal(r, i));

    glm::dvec3 hit = r.at(i.getT());
    double radius = std::sqrt(hit.x * hit.x + hit.y * hit.y);
    EXPECT_NEAR(0.75, radius, 0.01);
}
