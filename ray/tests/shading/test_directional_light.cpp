// Tests for DirectionalLight - GitHub Issue #4 (Shadow Attenuation)
#include <gtest/gtest.h>
#include <glm/gtc/matrix_transform.hpp>
#include "test_helpers.h"
#include "scene/light.h"
#include "SceneObjects/Sphere.h"

class DirectionalLightTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
    }

    std::unique_ptr<Scene> scene;
};

// Test: Distance attenuation always returns 1.0
TEST_F(DirectionalLightTest, DistanceAttenuationConstant) {
    DirectionalLight light(scene.get(),
                           glm::dvec3(0, -1, 0),  // direction (pointing down)
                           glm::dvec3(1, 1, 1));  // color

    // Directional light is at infinity, so no distance falloff
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(0, 0, 0)), TEST_EPSILON);
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(100, 100, 100)), TEST_EPSILON);
    EXPECT_NEAR(1.0, light.distanceAttenuation(glm::dvec3(-1000, 0, 500)), TEST_EPSILON);
}

// Test: getDirection returns negative of orientation (direction toward light)
TEST_F(DirectionalLightTest, GetDirectionReturnsNegativeOrientation) {
    // Light pointing down (-Y)
    DirectionalLight light(scene.get(),
                           glm::dvec3(0, -1, 0),
                           glm::dvec3(1, 1, 1));

    // Direction toward light should be +Y
    glm::dvec3 dir = light.getDirection(glm::dvec3(0, 0, 0));
    EXPECT_VEC3_NEAR(glm::dvec3(0, 1, 0), dir);
}

// Test: getDirection is same regardless of point
TEST_F(DirectionalLightTest, GetDirectionIndependentOfPoint) {
    DirectionalLight light(scene.get(),
                           glm::dvec3(0, 0, -1),  // pointing in -Z
                           glm::dvec3(1, 1, 1));

    glm::dvec3 dir1 = light.getDirection(glm::dvec3(0, 0, 0));
    glm::dvec3 dir2 = light.getDirection(glm::dvec3(100, 50, -30));
    glm::dvec3 dir3 = light.getDirection(glm::dvec3(-500, 0, 1000));

    EXPECT_VEC3_NEAR(dir1, dir2);
    EXPECT_VEC3_NEAR(dir2, dir3);
}

// Test: getColor returns light color
TEST_F(DirectionalLightTest, GetColor) {
    DirectionalLight light(scene.get(),
                           glm::dvec3(0, -1, 0),
                           glm::dvec3(0.8, 0.6, 0.4));

    EXPECT_VEC3_NEAR(glm::dvec3(0.8, 0.6, 0.4), light.getColor());
}

// Test: Shadow attenuation with no occluders
TEST_F(DirectionalLightTest, ShadowAttenuationNoOccluders) {
    DirectionalLight light(scene.get(),
                           glm::dvec3(0, -1, 0),
                           glm::dvec3(1, 1, 1));

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light.shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // No objects in scene, should be fully lit
    EXPECT_VEC3_NEAR(glm::dvec3(1, 1, 1), atten);
}

// Test: Shadow attenuation with opaque occluder
TEST_F(DirectionalLightTest, ShadowAttenuationWithOccluder) {
    // Light pointing down
    DirectionalLight* light = new DirectionalLight(scene.get(),
                                                    glm::dvec3(0, -1, 0),
                                                    glm::dvec3(1, 1, 1));
    scene->add(light);

    // Add opaque sphere above the test point
    Material opaqueMat;
    opaqueMat.setDiffuse(glm::dvec3(1, 0, 0));
    Sphere* occluder = new Sphere(scene.get(), &opaqueMat);
    // Position sphere at y=5 (above origin)
    occluder->setTransform(MatrixTransform(glm::translate(glm::dmat4(1.0), glm::dvec3(0, 5, 0))));
    scene->add(occluder);

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light->shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // Point is in shadow, attenuation should be 0
    EXPECT_VEC3_NEAR(glm::dvec3(0, 0, 0), atten);
}

// Test: Shadow attenuation with transmissive occluder
TEST_F(DirectionalLightTest, ShadowAttenuationWithTransmissive) {
    // Light pointing down
    DirectionalLight* light = new DirectionalLight(scene.get(),
                                                    glm::dvec3(0, -1, 0),
                                                    glm::dvec3(1, 1, 1));
    scene->add(light);

    // Add transmissive sphere
    Material transMat;
    transMat.setTransmissive(glm::dvec3(0.5, 0.7, 0.9));  // Tinted transmission
    Sphere* occluder = new Sphere(scene.get(), &transMat);
    occluder->setTransform(MatrixTransform(glm::translate(glm::dmat4(1.0), glm::dvec3(0, 5, 0))));
    scene->add(occluder);

    ray r = make_ray(glm::dvec3(0, 0, 0), glm::dvec3(0, 1, 0));
    glm::dvec3 atten = light->shadowAttenuation(r, glm::dvec3(0, 0, 0), isect());

    // Should return kt value
    EXPECT_VEC3_NEAR(glm::dvec3(0.5, 0.7, 0.9), atten);
}

// Test: Diagonal direction
TEST_F(DirectionalLightTest, DiagonalDirection) {
    glm::dvec3 orientation = glm::normalize(glm::dvec3(1, -1, 1));
    DirectionalLight light(scene.get(), orientation, glm::dvec3(1, 1, 1));

    glm::dvec3 dir = light.getDirection(glm::dvec3(0, 0, 0));
    glm::dvec3 expected = -orientation;

    EXPECT_VEC3_NEAR(expected, dir);
}
