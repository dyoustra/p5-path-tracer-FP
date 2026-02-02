// Tests for Cylinder::intersectLocal()
// Cylinder: radius 1, axis along Z, from z=0 to z=1
#include <gtest/gtest.h>
#include "test_helpers.h"
#include "SceneObjects/Cylinder.h"

class CylinderTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
        material = make_diffuse_material();
    }

    std::unique_ptr<Cylinder> makeCappedCylinder() {
        auto cyl = std::make_unique<Cylinder>(scene.get(), &material);
        cyl->setCapped(true);
        return cyl;
    }

    std::unique_ptr<Cylinder> makeUncappedCylinder() {
        auto cyl = std::make_unique<Cylinder>(scene.get(), &material);
        cyl->setCapped(false);
        return cyl;
    }

    std::unique_ptr<Scene> scene;
    Material material;
};

// Test: Ray hits body from side
TEST_F(CylinderTest, RayHitsBodyFromSide) {
    auto cyl = makeCappedCylinder();

    // Ray from x=-5 toward origin at height z=0.5
    ray r = make_ray(glm::dvec3(-5, 0, 0.5), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(cyl->intersectLocal(r, i));
    EXPECT_NEAR(4.0, i.getT(), TEST_EPSILON);  // Hits at x=-1

    // Normal should point outward in -X direction
    EXPECT_VEC3_NEAR(glm::dvec3(-1, 0, 0), i.getN());
}

// Test: Ray hits top cap
TEST_F(CylinderTest, RayHitsTopCap) {
    auto cyl = makeCappedCylinder();

    // Ray from above pointing down, inside radius
    ray r = make_ray(glm::dvec3(0, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(cyl->intersectLocal(r, i));
    EXPECT_NEAR(4.0, i.getT(), TEST_EPSILON);  // Hits at z=1

    // Normal should point up
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, 1), i.getN());
}

// Test: Ray hits bottom cap
TEST_F(CylinderTest, RayHitsBottomCap) {
    auto cyl = makeCappedCylinder();

    // Ray from below pointing up, inside radius
    ray r = make_ray(glm::dvec3(0, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(cyl->intersectLocal(r, i));
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);  // Hits at z=0

    // Normal should point down
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, -1), i.getN());
}

// Test: Uncapped cylinder - ray through center
TEST_F(CylinderTest, UncappedRayThroughCenter) {
    auto cyl = makeUncappedCylinder();

    // Ray along Z axis - should miss because cylinder is uncapped
    ray r = make_ray(glm::dvec3(0, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    // With uncapped cylinder, ray through center along axis should miss body
    // (no caps to hit, and body is around the axis)
    EXPECT_FALSE(cyl->intersectLocal(r, i));
}

// Test: Ray misses cylinder entirely
TEST_F(CylinderTest, RayMissesCylinder) {
    auto cyl = makeCappedCylinder();

    // Ray parallel but outside
    ray r = make_ray(glm::dvec3(3, 0, 0.5), glm::dvec3(0, 1, 0));
    isect i;

    EXPECT_FALSE(cyl->intersectLocal(r, i));
}

// Test: Ray parallel to axis, hits cap
TEST_F(CylinderTest, RayParallelToAxisHitsCap) {
    auto cyl = makeCappedCylinder();

    // Ray parallel to Z axis, offset but within radius
    ray r = make_ray(glm::dvec3(0.5, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(cyl->intersectLocal(r, i));
    // Should hit bottom cap at z=0
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);
}

// Test: Ray tangent to body
TEST_F(CylinderTest, RayTangentToBody) {
    auto cyl = makeCappedCylinder();

    // Ray tangent at x=1
    ray r = make_ray(glm::dvec3(1, -5, 0.5), glm::dvec3(0, 1, 0));
    isect i;

    ASSERT_TRUE(cyl->intersectLocal(r, i));
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);  // Tangent at y=0
}

// Test: Ray hits body at angle
TEST_F(CylinderTest, RayHitsBodyAtAngle) {
    auto cyl = makeCappedCylinder();

    ray r = make_ray(glm::dvec3(-5, -5, 0.5), glm::dvec3(1, 1, 0));
    isect i;

    ASSERT_TRUE(cyl->intersectLocal(r, i));

    // Hit point should be on cylinder surface (x² + y² = 1)
    glm::dvec3 hit = r.at(i.getT());
    double radius = std::sqrt(hit.x * hit.x + hit.y * hit.y);
    EXPECT_NEAR(1.0, radius, TEST_EPSILON);
}

// Test: Hit outside height range misses
TEST_F(CylinderTest, RayMissesOutsideHeight) {
    auto cyl = makeCappedCylinder();

    // Ray hits body surface but outside z=[0,1]
    ray r = make_ray(glm::dvec3(-5, 0, 2), glm::dvec3(1, 0, 0));
    isect i;

    EXPECT_FALSE(cyl->intersectLocal(r, i));
}

// Test: Body normal is perpendicular to axis
TEST_F(CylinderTest, BodyNormalPerpendicularToAxis) {
    auto cyl = makeCappedCylinder();

    ray r = make_ray(glm::dvec3(-5, 0, 0.5), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(cyl->intersectLocal(r, i));

    // Body normal should have no Z component
    EXPECT_NEAR(0.0, i.getN().z, TEST_EPSILON);
}
