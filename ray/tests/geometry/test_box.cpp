// Tests for Box::intersectLocal()
// Box is unit cube: [-0.5, 0.5] x [-0.5, 0.5] x [-0.5, 0.5]
#include <gtest/gtest.h>
#include "test_helpers.h"
#include "SceneObjects/Box.h"

class BoxTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
        material = make_diffuse_material();
        box = std::make_unique<Box>(scene.get(), &material);
    }

    std::unique_ptr<Scene> scene;
    Material material;
    std::unique_ptr<Box> box;
};

// Test: Ray hits front face (-Z)
TEST_F(BoxTest, RayHitsFrontFace) {
    ray r = make_ray(glm::dvec3(0, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    EXPECT_NEAR(4.5, i.getT(), TEST_EPSILON);  // Hit at z = -0.5
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, -1), i.getN());
}

// Test: Ray hits back face (+Z)
TEST_F(BoxTest, RayHitsBackFace) {
    ray r = make_ray(glm::dvec3(0, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    EXPECT_NEAR(4.5, i.getT(), TEST_EPSILON);  // Hit at z = 0.5
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, 1), i.getN());
}

// Test: Ray hits left face (-X)
TEST_F(BoxTest, RayHitsLeftFace) {
    ray r = make_ray(glm::dvec3(-5, 0, 0), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    EXPECT_NEAR(4.5, i.getT(), TEST_EPSILON);
    EXPECT_VEC3_NEAR(glm::dvec3(-1, 0, 0), i.getN());
}

// Test: Ray hits right face (+X)
TEST_F(BoxTest, RayHitsRightFace) {
    ray r = make_ray(glm::dvec3(5, 0, 0), glm::dvec3(-1, 0, 0));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    EXPECT_NEAR(4.5, i.getT(), TEST_EPSILON);
    EXPECT_VEC3_NEAR(glm::dvec3(1, 0, 0), i.getN());
}

// Test: Ray hits top face (+Y)
TEST_F(BoxTest, RayHitsTopFace) {
    ray r = make_ray(glm::dvec3(0, 5, 0), glm::dvec3(0, -1, 0));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    EXPECT_NEAR(4.5, i.getT(), TEST_EPSILON);
    EXPECT_VEC3_NEAR(glm::dvec3(0, 1, 0), i.getN());
}

// Test: Ray hits bottom face (-Y)
TEST_F(BoxTest, RayHitsBottomFace) {
    ray r = make_ray(glm::dvec3(0, -5, 0), glm::dvec3(0, 1, 0));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    EXPECT_NEAR(4.5, i.getT(), TEST_EPSILON);
    EXPECT_VEC3_NEAR(glm::dvec3(0, -1, 0), i.getN());
}

// Test: Ray misses box
TEST_F(BoxTest, RayMissesBox) {
    ray r = make_ray(glm::dvec3(2, 0, -5), glm::dvec3(0, 0, 1));
    isect i;

    EXPECT_FALSE(box->intersectLocal(r, i));
}

// Test: Ray parallel to face (misses)
TEST_F(BoxTest, RayParallelToFace) {
    // Ray parallel to XY plane, above the box
    ray r = make_ray(glm::dvec3(0, 0, 2), glm::dvec3(1, 0, 0));
    isect i;

    EXPECT_FALSE(box->intersectLocal(r, i));
}

// Test: Ray hits corner region (still reports face normal)
TEST_F(BoxTest, RayHitsCorner) {
    // Ray aimed at corner (0.5, 0.5, -0.5)
    ray r = make_ray(glm::dvec3(0.5, 0.5, -5), glm::dvec3(0, 0, 1));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    // Should still get face normal, not corner normal
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, -1), i.getN());
}

// Test: Ray at diagonal angle
TEST_F(BoxTest, RayAtAngle) {
    ray r = make_ray(glm::dvec3(-5, -5, -5), glm::dvec3(1, 1, 1));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));

    // Verify hit point is on box surface
    glm::dvec3 hit = r.at(i.getT());
    bool onSurface = (std::abs(std::abs(hit.x) - 0.5) < TEST_EPSILON) ||
                     (std::abs(std::abs(hit.y) - 0.5) < TEST_EPSILON) ||
                     (std::abs(std::abs(hit.z) - 0.5) < TEST_EPSILON);
    EXPECT_TRUE(onSurface);
}

// Test: Ray origin inside box
TEST_F(BoxTest, RayOriginInsideBox) {
    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
    EXPECT_NEAR(0.5, i.getT(), TEST_EPSILON);  // Exits at x=0.5
}

// Test: Ray grazes edge (should still hit)
TEST_F(BoxTest, RayGrazesEdge) {
    // Ray along the edge where z=-0.5 and y=-0.5
    ray r = make_ray(glm::dvec3(-5, -0.5, -0.5), glm::dvec3(1, 0, 0));
    isect i;

    ASSERT_TRUE(box->intersectLocal(r, i));
}
