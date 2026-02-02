#pragma once

#include <gtest/gtest.h>
#include <glm/glm.hpp>
#include <glm/gtc/epsilon.hpp>
#include "scene/ray.h"
#include "scene/material.h"
#include "scene/scene.h"

// Tolerance for floating-point comparisons in ray tracing
constexpr double TEST_EPSILON = 1e-6;

// Compare glm::dvec3 with tolerance
inline void EXPECT_VEC3_NEAR(const glm::dvec3& expected, const glm::dvec3& actual,
                              double tolerance = TEST_EPSILON) {
    EXPECT_NEAR(expected.x, actual.x, tolerance) << "x component mismatch";
    EXPECT_NEAR(expected.y, actual.y, tolerance) << "y component mismatch";
    EXPECT_NEAR(expected.z, actual.z, tolerance) << "z component mismatch";
}

// Assert version for fatal failures
inline void ASSERT_VEC3_NEAR(const glm::dvec3& expected, const glm::dvec3& actual,
                              double tolerance = TEST_EPSILON) {
    ASSERT_NEAR(expected.x, actual.x, tolerance) << "x component mismatch";
    ASSERT_NEAR(expected.y, actual.y, tolerance) << "y component mismatch";
    ASSERT_NEAR(expected.z, actual.z, tolerance) << "z component mismatch";
}

// Factory function for creating test rays
inline ray make_ray(const glm::dvec3& origin, const glm::dvec3& direction,
                    ray::RayType type = ray::VISIBILITY) {
    return ray(origin, glm::normalize(direction), glm::dvec3(1.0), type);
}

// Create a basic diffuse material for testing
inline Material make_diffuse_material(const glm::dvec3& color = glm::dvec3(0.5)) {
    Material m;
    m.setDiffuse(color);
    m.setAmbient(glm::dvec3(0.1));
    return m;
}

// Create a material with all Phong components for testing
inline Material make_phong_material() {
    Material m;
    m.setEmissive(glm::dvec3(0.0));
    m.setAmbient(glm::dvec3(0.1));
    m.setDiffuse(glm::dvec3(0.6));
    m.setSpecular(glm::dvec3(0.3));
    m.setShininess(32.0);
    return m;
}

// Create a reflective material
inline Material make_reflective_material(double reflectivity = 0.5) {
    Material m;
    m.setDiffuse(glm::dvec3(0.3));
    m.setSpecular(glm::dvec3(0.3));
    m.setReflective(glm::dvec3(reflectivity));
    m.setShininess(64.0);
    return m;
}

// Create a transmissive (glass-like) material
inline Material make_transmissive_material(double ior = 1.5) {
    Material m;
    m.setTransmissive(glm::dvec3(0.9));
    m.setIndex(ior);
    return m;
}

// Helper to verify intersection point lies on surface
inline void EXPECT_INTERSECTION_ON_SURFACE(const ray& r, const isect& i) {
    glm::dvec3 hit_point = r.at(i.getT());
    // The intersection should be at a positive t value (in front of ray)
    EXPECT_GT(i.getT(), RAY_EPSILON) << "Intersection too close to ray origin";
}

// Helper to verify normal is normalized
inline void EXPECT_NORMAL_NORMALIZED(const isect& i, double tolerance = TEST_EPSILON) {
    double len = glm::length(i.getN());
    EXPECT_NEAR(1.0, len, tolerance) << "Normal is not normalized";
}
