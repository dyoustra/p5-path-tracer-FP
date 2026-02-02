// Tests for Sphere::intersectLocal()
#include <gtest/gtest.h>
#include "test_helpers.h"
#include "SceneObjects/Sphere.h"

class SphereTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
        material = make_diffuse_material();
        sphere = std::make_unique<Sphere>(scene.get(), &material);
    }

    std::unique_ptr<Scene> scene;
    Material material;
    std::unique_ptr<Sphere> sphere;
};

// Test: Ray hits sphere through center
TEST_F(SphereTest, RayHitsThroughCenter) {
    // Ray from z=-5 toward origin, hits unit sphere at z=-1
    ray r = make_ray(glm::dvec3(0, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(sphere->intersectLocal(r, i));

    // First hit at z=-1, so t = 5 - 1 = 4
    EXPECT_NEAR(4.0, i.getT(), TEST_EPSILON);

    // Normal points toward camera (-Z direction)
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, -1), i.getN());
}

// Test: Ray misses sphere entirely
TEST_F(SphereTest, RayMissesSphere) {
    // Ray parallel to sphere, offset by 2 units
    ray r = make_ray(glm::dvec3(2, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    EXPECT_FALSE(sphere->intersectLocal(r, i));
}

// Test: Ray tangent to sphere (discriminant = 0)
TEST_F(SphereTest, RayGrazesSphere) {
    // Ray tangent at x=1, y=0
    ray r = make_ray(glm::dvec3(1, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(sphere->intersectLocal(r, i));
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);  // Hits at z=0
    EXPECT_VEC3_NEAR(glm::dvec3(1, 0, 0), i.getN());
}

// Test: Ray origin inside sphere
TEST_F(SphereTest, RayOriginInsideSphere) {
    // Ray starts at origin (inside sphere)
    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(sphere->intersectLocal(r, i));
    EXPECT_NEAR(1.0, i.getT(), TEST_EPSILON);  // Exits at z=1
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, 1), i.getN());
}

// Test: Ray behind sphere (pointing away)
TEST_F(SphereTest, RayBehindSphere) {
    // Ray starts past sphere, pointing away
    ray r = make_ray(glm::dvec3(0, 0, 5), glm::dvec3(0, 0, 1));
    isect i;

    EXPECT_FALSE(sphere->intersectLocal(r, i));
}

// Test: Ray hits at angle
TEST_F(SphereTest, RayHitsAtAngle) {
    // Ray at 45 degrees
    ray r = make_ray(glm::dvec3(-5, 0, -5), glm::dvec3(1, 0, 1));
    isect i;

    ASSERT_TRUE(sphere->intersectLocal(r, i));

    // Verify hit point is on sphere surface (radius 1)
    glm::dvec3 hit = r.at(i.getT());
    EXPECT_NEAR(1.0, glm::length(hit), TEST_EPSILON);
}

// Test: Normal is perpendicular to surface
TEST_F(SphereTest, NormalPerpendicular) {
    ray r = make_ray(glm::dvec3(0, 3, 3), glm::dvec3(0, -1, -1));
    isect i;

    ASSERT_TRUE(sphere->intersectLocal(r, i));

    // For a sphere at origin, normal = normalized hit point
    glm::dvec3 hit = r.at(i.getT());
    EXPECT_VEC3_NEAR(glm::normalize(hit), i.getN());
}

// Test: Ray along X axis
TEST_F(SphereTest, RayAlongXAxis) {
    ray r = make_ray(glm::dvec3(-5, 0, 0), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(sphere->intersectLocal(r, i));
    EXPECT_NEAR(4.0, i.getT(), TEST_EPSILON);  // Hits at x=-1
    EXPECT_VEC3_NEAR(glm::dvec3(-1, 0, 0), i.getN());
}

// Test: Ray along Y axis
TEST_F(SphereTest, RayAlongYAxis) {
    ray r = make_ray(glm::dvec3(0, -5, 0), glm::dvec3(0, 1, 0));
    isect i;

    ASSERT_TRUE(sphere->intersectLocal(r, i));
    EXPECT_NEAR(4.0, i.getT(), TEST_EPSILON);
    EXPECT_VEC3_NEAR(glm::dvec3(0, -1, 0), i.getN());
}

// Test: Hit point lies on sphere
TEST_F(SphereTest, HitPointOnSphere) {
    ray r = make_ray(glm::dvec3(2, 3, -5), glm::dvec3(-0.2, -0.3, 1));
    isect i;

    if (sphere->intersectLocal(r, i)) {
        glm::dvec3 hit = r.at(i.getT());
        // Hit should be on unit sphere
        EXPECT_NEAR(1.0, glm::length(hit), TEST_EPSILON);
    }
}
