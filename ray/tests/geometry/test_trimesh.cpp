// Tests for TrimeshFace - GitHub Issues #1 (Intersection) and #8 (Phong Interpolation)
#include <gtest/gtest.h>
#include "test_helpers.h"
#include "SceneObjects/trimesh.h"

class TrimeshTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
        material = make_diffuse_material();
    }

    // Helper to create a simple triangle in the XY plane at z=0
    // Vertices: A(0,0,0), B(1,0,0), C(0,1,0)
    std::unique_ptr<Trimesh> makeXYTriangle() {
        auto mesh = std::make_unique<Trimesh>(scene.get(), &material, MatrixTransform());
        mesh->addVertex(glm::dvec3(0, 0, 0));  // A
        mesh->addVertex(glm::dvec3(1, 0, 0));  // B
        mesh->addVertex(glm::dvec3(0, 1, 0));  // C
        mesh->addFace(0, 1, 2);
        return mesh;
    }

    // Helper to create a triangle offset in Z
    std::unique_ptr<Trimesh> makeOffsetTriangle(double z) {
        auto mesh = std::make_unique<Trimesh>(scene.get(), &material, MatrixTransform());
        mesh->addVertex(glm::dvec3(0, 0, z));
        mesh->addVertex(glm::dvec3(1, 0, z));
        mesh->addVertex(glm::dvec3(0, 1, z));
        mesh->addFace(0, 1, 2);
        return mesh;
    }

    std::unique_ptr<Scene> scene;
    Material material;
};

// Test: Ray hits triangle center
TEST_F(TrimeshTest, RayHitsTriangleCenter) {
    auto mesh = makeOffsetTriangle(0);

    // Ray from z=5 pointing toward origin, should hit triangle at z=0
    ray r = make_ray(glm::dvec3(0.25, 0.25, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);

    // Normal should point in +Z direction (toward ray origin)
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, 1), i.getN());
}

// Test: Ray misses triangle (outside bounds)
TEST_F(TrimeshTest, RayMissesTriangle) {
    auto mesh = makeXYTriangle();

    // Ray aimed outside the triangle
    ray r = make_ray(glm::dvec3(2, 2, 5), glm::dvec3(0, 0, -1));
    isect i;

    EXPECT_FALSE(mesh->intersectLocal(r, i));
}

// Test: Ray parallel to triangle plane (no intersection)
TEST_F(TrimeshTest, RayParallelToTriangle) {
    auto mesh = makeXYTriangle();

    // Ray parallel to XY plane
    ray r = make_ray(glm::dvec3(0, 0, 1), glm::dvec3(1, 0, 0));
    isect i;

    EXPECT_FALSE(mesh->intersectLocal(r, i));
}

// Test: Ray hits triangle at vertex A
TEST_F(TrimeshTest, RayHitsVertexA) {
    auto mesh = makeOffsetTriangle(0);

    ray r = make_ray(glm::dvec3(0, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    // Should hit at vertex A (edge case - on boundary)
    ASSERT_TRUE(mesh->intersectLocal(r, i));
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);
}

// Test: Ray hits triangle edge (between A and B)
TEST_F(TrimeshTest, RayHitsEdgeAB) {
    auto mesh = makeOffsetTriangle(0);

    // Point on edge AB: (0.5, 0, 0)
    ray r = make_ray(glm::dvec3(0.5, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));
    EXPECT_NEAR(5.0, i.getT(), TEST_EPSILON);
}

// Test: Ray behind triangle (negative t)
TEST_F(TrimeshTest, RayBehindTriangle) {
    auto mesh = makeOffsetTriangle(0);

    // Ray pointing away from triangle
    ray r = make_ray(glm::dvec3(0.25, 0.25, -5), glm::dvec3(0, 0, -1));
    isect i;

    EXPECT_FALSE(mesh->intersectLocal(r, i));
}

// Test: Ray origin on triangle plane (t near 0)
TEST_F(TrimeshTest, RayOriginNearTriangle) {
    auto mesh = makeOffsetTriangle(0);

    // Ray very close to triangle (within RAY_EPSILON)
    ray r = make_ray(glm::dvec3(0.25, 0.25, RAY_EPSILON / 2), glm::dvec3(0, 0, -1));
    isect i;

    // Should not intersect (t < RAY_EPSILON)
    EXPECT_FALSE(mesh->intersectLocal(r, i));
}

// Test: Hit point lies on the triangle plane
TEST_F(TrimeshTest, HitPointOnPlane) {
    auto mesh = makeOffsetTriangle(2.0);

    ray r = make_ray(glm::dvec3(0.25, 0.25, 10), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    glm::dvec3 hit = r.at(i.getT());
    EXPECT_NEAR(2.0, hit.z, TEST_EPSILON);
}

// Test: Degenerate triangle (collinear vertices) should not be added
TEST_F(TrimeshTest, DegenerateTriangleNotAdded) {
    auto mesh = std::make_unique<Trimesh>(scene.get(), &material, MatrixTransform());
    mesh->addVertex(glm::dvec3(0, 0, 0));
    mesh->addVertex(glm::dvec3(1, 0, 0));
    mesh->addVertex(glm::dvec3(2, 0, 0));  // Collinear!
    mesh->addFace(0, 1, 2);

    // Ray should miss because degenerate faces aren't added
    ray r = make_ray(glm::dvec3(1, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    EXPECT_FALSE(mesh->intersectLocal(r, i));
}

// ============================================================================
// Phong Interpolation Tests - GitHub Issue #8
// ============================================================================

class TrimeshPhongTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
        material = make_diffuse_material();
    }

    // Create a triangle with custom vertex normals for Phong interpolation testing
    // Vertices in XY plane at z=0, but normals point in different directions
    std::unique_ptr<Trimesh> makeTriangleWithNormals(
        const glm::dvec3& n0, const glm::dvec3& n1, const glm::dvec3& n2) {
        auto mesh = std::make_unique<Trimesh>(scene.get(), &material, MatrixTransform());

        // Triangle: A(0,0,0), B(1,0,0), C(0,1,0)
        mesh->addVertex(glm::dvec3(0, 0, 0));
        mesh->addVertex(glm::dvec3(1, 0, 0));
        mesh->addVertex(glm::dvec3(0, 1, 0));

        // Add custom normals for each vertex
        mesh->addNormal(glm::normalize(n0));
        mesh->addNormal(glm::normalize(n1));
        mesh->addNormal(glm::normalize(n2));

        // Add face with normal indices
        mesh->addFace(0, 1, 2);

        return mesh;
    }

    std::unique_ptr<Scene> scene;
    Material material;
};

// Test: With uniform normals, interpolated normal equals vertex normals
TEST_F(TrimeshPhongTest, UniformNormalsNoInterpolation) {
    glm::dvec3 uniformNormal(0, 0, 1);
    auto mesh = makeTriangleWithNormals(uniformNormal, uniformNormal, uniformNormal);

    // Ray hitting center of triangle
    ray r = make_ray(glm::dvec3(0.25, 0.25, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    // Interpolated normal should equal uniform normal
    EXPECT_VEC3_NEAR(uniformNormal, i.getN());
}

// Test: Hit at vertex A returns vertex A's normal
TEST_F(TrimeshPhongTest, NormalAtVertexA) {
    glm::dvec3 n0(0, 0, 1);    // A's normal
    glm::dvec3 n1(1, 0, 1);    // B's normal (tilted)
    glm::dvec3 n2(0, 1, 1);    // C's normal (tilted)
    auto mesh = makeTriangleWithNormals(n0, n1, n2);

    // Ray hitting exactly at vertex A (0, 0, 0)
    ray r = make_ray(glm::dvec3(0, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    // At vertex A, barycentric coords are (1, 0, 0), so normal = n0
    EXPECT_VEC3_NEAR(glm::normalize(n0), i.getN());
}

// Test: Hit at vertex B returns vertex B's normal
TEST_F(TrimeshPhongTest, NormalAtVertexB) {
    glm::dvec3 n0(0, 0, 1);
    glm::dvec3 n1(1, 0, 0);    // B's normal (pointing in X)
    glm::dvec3 n2(0, 1, 1);
    auto mesh = makeTriangleWithNormals(n0, n1, n2);

    // Ray hitting at vertex B (1, 0, 0)
    ray r = make_ray(glm::dvec3(1, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    // At vertex B, barycentric coords are (0, 1, 0), so normal = n1
    EXPECT_VEC3_NEAR(glm::normalize(n1), i.getN());
}

// Test: Hit at centroid returns averaged normal
TEST_F(TrimeshPhongTest, NormalAtCentroid) {
    // Three orthogonal normals
    glm::dvec3 n0(1, 0, 0);
    glm::dvec3 n1(0, 1, 0);
    glm::dvec3 n2(0, 0, 1);
    auto mesh = makeTriangleWithNormals(n0, n1, n2);

    // Centroid of triangle is at ((0+1+0)/3, (0+0+1)/3, 0) = (1/3, 1/3, 0)
    ray r = make_ray(glm::dvec3(1.0/3.0, 1.0/3.0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    // At centroid, barycentric coords are (1/3, 1/3, 1/3)
    // Interpolated = (n0 + n1 + n2) / 3, then normalized
    glm::dvec3 expected = glm::normalize(n0 + n1 + n2);
    EXPECT_VEC3_NEAR(expected, i.getN());
}

// Test: Hit on edge AB (midpoint) interpolates between n0 and n1
TEST_F(TrimeshPhongTest, NormalOnEdgeAB) {
    glm::dvec3 n0(0, 0, 1);
    glm::dvec3 n1(0, 1, 0);
    glm::dvec3 n2(1, 0, 0);  // C's normal (not used for edge AB)
    auto mesh = makeTriangleWithNormals(n0, n1, n2);

    // Midpoint of edge AB is (0.5, 0, 0)
    ray r = make_ray(glm::dvec3(0.5, 0, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    // On edge AB, barycentric coords are (0.5, 0.5, 0)
    // Interpolated = 0.5*n0 + 0.5*n1 + 0*n2
    glm::dvec3 expected = glm::normalize(0.5 * n0 + 0.5 * n1);
    EXPECT_VEC3_NEAR(expected, i.getN());
}

// Test: Interpolated normals are always normalized
TEST_F(TrimeshPhongTest, InterpolatedNormalIsNormalized) {
    // Non-unit normals (will be normalized on add)
    glm::dvec3 n0(1, 1, 1);
    glm::dvec3 n1(2, 0, 1);
    glm::dvec3 n2(0, 3, 1);
    auto mesh = makeTriangleWithNormals(n0, n1, n2);

    // Hit at arbitrary point inside triangle
    ray r = make_ray(glm::dvec3(0.2, 0.3, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    // Normal must be unit length
    EXPECT_NEAR(1.0, glm::length(i.getN()), TEST_EPSILON);
}

// Test: Flat shading (no per-vertex normals) uses face normal
TEST_F(TrimeshPhongTest, FlatShadingUsesFaceNormal) {
    auto mesh = std::make_unique<Trimesh>(scene.get(), &material, MatrixTransform());

    // Triangle in XY plane - only add vertices, no normals
    mesh->addVertex(glm::dvec3(0, 0, 0));
    mesh->addVertex(glm::dvec3(1, 0, 0));
    mesh->addVertex(glm::dvec3(0, 1, 0));
    mesh->addFace(0, 1, 2);  // No normal indices = flat shading

    ray r = make_ray(glm::dvec3(0.25, 0.25, 5), glm::dvec3(0, 0, -1));
    isect i;

    ASSERT_TRUE(mesh->intersectLocal(r, i));

    // Face normal for XY plane triangle should be (0, 0, 1) or (0, 0, -1)
    // depending on vertex winding
    EXPECT_NEAR(0.0, i.getN().x, TEST_EPSILON);
    EXPECT_NEAR(0.0, i.getN().y, TEST_EPSILON);
    EXPECT_NEAR(1.0, std::abs(i.getN().z), TEST_EPSILON);
}
