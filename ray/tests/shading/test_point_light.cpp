// Tests for PointLight - GitHub Issues #3 (Distance Attenuation) and #5 (Shadow Attenuation)
#include <gtest/gtest.h>
#include <glm/gtc/matrix_transform.hpp>
#include "test_helpers.h"
#include "scene/light.h"
#include "SceneObjects/Sphere.h"

class PointLightTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
    }

    std::unique_ptr<Scene> scene;
};

// Test: Constant attenuation (a=1, b=0, c=0) always returns 1
TEST_F(PointLightTest, ConstantAttenuation) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 5, 0),    // position
                     glm::dvec3(1, 1, 1),    // color
                     1.0, 0.0, 0.0);         // a, b, c (constant)

    // Should return 1.0 regardless of distance
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(0, 0, 0)), TEST_EPSILON);
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(0, 100, 0)), TEST_EPSILON);
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(100, 100, 100)), TEST_EPSILON);
}

// Test: Linear attenuation (a=0, b=1, c=0)
TEST_F(PointLightTest, LinearAttenuation) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 0, 0),    // light at origin
                     glm::dvec3(1, 1, 1),
                     0.0, 1.0, 0.0);         // linear only

    // At distance d: f(d) = min(1, 1/(0 + 1*d + 0)) = min(1, 1/d)

    // At d=1: 1/1 = 1
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(1, 0, 0)), TEST_EPSILON);

    // At d=2: 1/2 = 0.5
    EXPECT_NEAR(0.5, light.distanceAttenuation(glm::dvec3(2, 0, 0)), TEST_EPSILON);

    // At d=4: 1/4 = 0.25
    EXPECT_NEAR(0.25, light.distanceAttenuation(glm::dvec3(4, 0, 0)), TEST_EPSILON);
}

// Test: Quadratic attenuation (a=0, b=0, c=1) - inverse square law
TEST_F(PointLightTest, QuadraticAttenuation) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 0, 0),
                     glm::dvec3(1, 1, 1),
                     0.0, 0.0, 1.0);         // quadratic only

    // At distance d: f(d) = min(1, 1/(0 + 0 + 1*d²)) = min(1, 1/d²)

    // At d=1: 1/1 = 1
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(1, 0, 0)), TEST_EPSILON);

    // At d=2: 1/4 = 0.25
    EXPECT_NEAR(0.25, light.distanceAttenuation(glm::dvec3(2, 0, 0)), TEST_EPSILON);

    // At d=3: 1/9 ≈ 0.111
    EXPECT_NEAR(1.0/9.0, light.distanceAttenuation(glm::dvec3(3, 0, 0)), TEST_EPSILON);
}

// Test: Combined attenuation (a=1, b=0.5, c=0.25)
TEST_F(PointLightTest, CombinedAttenuation) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 0, 0),
                     glm::dvec3(1, 1, 1),
                     1.0, 0.5, 0.25);

    // At d=2: 1/(1 + 0.5*2 + 0.25*4) = 1/(1 + 1 + 1) = 1/3
    EXPECT_NEAR(1.0/3.0, light.distanceAttenuation(glm::dvec3(2, 0, 0)), TEST_EPSILON);
}

// Test: Attenuation clamped to max 1.0
TEST_F(PointLightTest, AttenuationClampedToOne) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 0, 0),
                     glm::dvec3(1, 1, 1),
                     0.1, 0.0, 0.0);  // 1/0.1 = 10, but should clamp to 1

    // At any distance, should not exceed 1.0
    double atten = light.distanceAttenuation(glm::dvec3(0.001, 0, 0));
    EXPECT_LE(atten, 1.0);
}

// Test: getDirection returns normalized vector toward light
TEST_F(PointLightTest, GetDirectionNormalized) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 10, 0),   // light above
                     glm::dvec3(1, 1, 1),
                     1.0, 0.0, 0.0);

    glm::dvec3 dir = light.getDirection(glm::dvec3(0, 0, 0));

    // Should point from origin toward light (0,10,0) = (0,1,0)
    EXPECT_VEC3_NEAR(glm::dvec3(0, 1, 0), dir);

    // Should be normalized
    EXPECT_NEAR(1.0, glm::length(dir), TEST_EPSILON);
}

// Test: getDirection from different point
TEST_F(PointLightTest, GetDirectionFromPoint) {
    PointLight light(scene.get(),
                     glm::dvec3(5, 5, 0),
                     glm::dvec3(1, 1, 1),
                     1.0, 0.0, 0.0);

    // From (0,0,0) to (5,5,0): direction is (1,1,0)/sqrt(2)
    glm::dvec3 dir = light.getDirection(glm::dvec3(0, 0, 0));

    glm::dvec3 expected = glm::normalize(glm::dvec3(5, 5, 0));
    EXPECT_VEC3_NEAR(expected, dir);
}

// Test: getColor returns light color
TEST_F(PointLightTest, GetColor) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 0, 0),
                     glm::dvec3(0.5, 0.7, 0.9),
                     1.0, 0.0, 0.0);

    EXPECT_VEC3_NEAR(glm::dvec3(0.5, 0.7, 0.9), light.getColor());
}

// Test: Distance attenuation with 3D distance
TEST_F(PointLightTest, ThreeDimensionalDistance) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 0, 0),
                     glm::dvec3(1, 1, 1),
                     0.0, 0.0, 1.0);  // quadratic

    // Point at (3, 4, 0): distance = 5
    // Attenuation = 1/25 = 0.04
    EXPECT_NEAR(0.04, light.distanceAttenuation(glm::dvec3(3, 4, 0)), TEST_EPSILON);
}

// Test: Point at light position (distance = 0)
TEST_F(PointLightTest, ZeroDistance) {
    PointLight light(scene.get(),
                     glm::dvec3(5, 5, 5),
                     glm::dvec3(1, 1, 1),
                     1.0, 1.0, 1.0);

    // At the light position, distance = 0
    // Attenuation = min(1, 1/(1 + 0 + 0)) = 1
    double atten = light.distanceAttenuation(glm::dvec3(5, 5, 5));
    EXPECT_NEAR(1.0, atten, TEST_EPSILON);
}

// ============================================================================
// Shadow Attenuation Tests - GitHub Issue #5
// ============================================================================

// Test: Shadow attenuation with no occluders
TEST_F(PointLightTest, ShadowAttenuationNoOccluders) {
    PointLight light(scene.get(),
                     glm::dvec3(0, 10, 0),  // light above
                     glm::dvec3(1, 1, 1),
                     1.0, 0.0, 0.0);

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light.shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // No objects blocking, should be fully lit
    EXPECT_VEC3_NEAR(glm::dvec3(1, 1, 1), atten);
}

// Test: Shadow attenuation with opaque occluder between point and light
TEST_F(PointLightTest, ShadowAttenuationWithOccluder) {
    // Light at y=10
    PointLight* light = new PointLight(scene.get(),
                                        glm::dvec3(0, 10, 0),
                                        glm::dvec3(1, 1, 1),
                                        1.0, 0.0, 0.0);
    scene->add(light);

    // Add opaque sphere at y=5 (between origin and light)
    Material opaqueMat;
    opaqueMat.setDiffuse(glm::dvec3(1, 0, 0));
    Sphere* occluder = new Sphere(scene.get(), &opaqueMat);
    occluder->setTransform(MatrixTransform(glm::translate(glm::dmat4(1.0), glm::dvec3(0, 5, 0))));
    scene->add(occluder);

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light->shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // Point is in shadow, attenuation should be 0
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, 0), atten);
}

// Test: Shadow attenuation with transmissive occluder
TEST_F(PointLightTest, ShadowAttenuationWithTransmissive) {
    // Light at y=10
    PointLight* light = new PointLight(scene.get(),
                                        glm::dvec3(0, 10, 0),
                                        glm::dvec3(1, 1, 1),
                                        1.0, 0.0, 0.0);
    scene->add(light);

    // Add transmissive sphere (tinted glass)
    Material transMat;
    transMat.setTransmissive(glm::dvec3(0.8, 0.5, 0.3));
    Sphere* occluder = new Sphere(scene.get(), &transMat);
    occluder->setTransform(MatrixTransform(glm::translate(glm::dmat4(1.0), glm::dvec3(0, 5, 0))));
    scene->add(occluder);

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light->shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // Should return kt (transmissive color)
    EXPECT_VEC3_NEAR(glm::dvec3(0.8, 0.5, 0.3), atten);
}

// Test: Shadow attenuation - occluder behind light (should not block)
TEST_F(PointLightTest, ShadowAttenuationOccluderBehindLight) {
    // Light at y=5
    PointLight* light = new PointLight(scene.get(),
                                        glm::dvec3(0, 5, 0),
                                        glm::dvec3(1, 1, 1),
                                        1.0, 0.0, 0.0);
    scene->add(light);

    // Add sphere at y=10 (behind the light from origin's perspective)
    Material opaqueMat;
    opaqueMat.setDiffuse(glm::dvec3(1, 0, 0));
    Sphere* occluder = new Sphere(scene.get(), &opaqueMat);
    occluder->setTransform(MatrixTransform(glm::translate(glm::dmat4(1.0), glm::dvec3(0, 10, 0))));
    scene->add(occluder);

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light->shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // Occluder is behind light, should be fully lit
    EXPECT_VEC3_NEAR(glm::dvec3(1, 1, 1), atten);
}

// Test: Shadow attenuation with multiple transmissive objects
TEST_F(PointLightTest, ShadowAttenuationMultipleTransmissive) {
    // Light at y=15
    PointLight* light = new PointLight(scene.get(),
                                        glm::dvec3(0, 15, 0),
                                        glm::dvec3(1, 1, 1),
                                        1.0, 0.0, 0.0);
    scene->add(light);

    // First transmissive sphere at y=5
    Material transMat1;
    transMat1.setTransmissive(glm::dvec3(0.5, 1.0, 1.0));  // Red filter
    Sphere* occluder1 = new Sphere(scene.get(), &transMat1);
    occluder1->setTransform(MatrixTransform(glm::translate(glm::dmat4(1.0), glm::dvec3(0, 5, 0))));
    scene->add(occluder1);

    // Second transmissive sphere at y=10
    Material transMat2;
    transMat2.setTransmissive(glm::dvec3(1.0, 0.5, 1.0));  // Green filter
    Sphere* occluder2 = new Sphere(scene.get(), &transMat2);
    occluder2->setTransform(MatrixTransform(glm::translate(glm::dmat4(1.0), glm::dvec3(0, 10, 0))));
    scene->add(occluder2);

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light->shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // Combined: (0.5, 1.0, 1.0) * (1.0, 0.5, 1.0) = (0.5, 0.5, 1.0)
    EXPECT_VEC3_NEAR(glm::dvec3(0.5, 0.5, 1.0), atten);
}
