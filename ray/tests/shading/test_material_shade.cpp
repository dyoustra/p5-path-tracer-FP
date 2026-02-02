// Tests for Material::shade() - GitHub Issue #2 (Phong Shading)
#include <gtest/gtest.h>
#include "test_helpers.h"
#include "scene/light.h"
#include "SceneObjects/Sphere.h"

class MaterialShadeTest : public ::testing::Test {
protected:
    void SetUp() override {
        scene = std::make_unique<Scene>();
    }

    std::unique_ptr<Scene> scene;
};

// Test: Emissive component only
TEST_F(MaterialShadeTest, EmissiveOnly) {
    Material m;
    m.setEmissive(glm::dvec3(1.0, 0.5, 0.0));
    // All other components default to 0

    Sphere sphere(scene.get(), &m);

    ray r = make_ray(glm::dvec3(0, 0, -5), glm::dvec3(0, 0, 1));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // Should be just the emissive component
    EXPECT_VEC3_NEAR(glm::dvec3(1.0, 0.5, 0.0), color);
}

// Test: Ambient component only
TEST_F(MaterialShadeTest, AmbientOnly) {
    scene->addAmbient(glm::dvec3(0.5, 0.5, 0.5));

    Material m;
    m.setAmbient(glm::dvec3(0.4, 0.4, 0.4));

    Sphere sphere(scene.get(), &m);

    ray r = make_ray(glm::dvec3(0, 0, -5), glm::dvec3(0, 0, 1));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // Ambient = ka * Ia = (0.4) * (0.5) = 0.2
    EXPECT_VEC3_NEAR(glm::dvec3(0.2, 0.2, 0.2), color);
}

// Test: Diffuse with light directly above
TEST_F(MaterialShadeTest, DiffuseDirectLight) {
    // Add a directional light pointing down (-Y)
    auto* light = new DirectionalLight(scene.get(),
                                        glm::dvec3(0, -1, 0),  // direction (pointing down)
                                        glm::dvec3(1, 1, 1));  // white light
    scene->add(light);

    Material m;
    m.setDiffuse(glm::dvec3(0.8, 0.0, 0.0));  // Red diffuse

    Sphere sphere(scene.get(), &m);

    // Ray hitting top of sphere (normal points up +Y)
    ray r = make_ray(glm::dvec3(0, 5, 0), glm::dvec3(0, -1, 0));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // Normal is (0,1,0), light dir toward surface is (0,-1,0)
    // L (toward light) = (0,1,0)
    // N·L = 1 (perpendicular incidence)
    // Diffuse = kd * (N·L) = 0.8 * 1 = 0.8
    EXPECT_NEAR(0.8, color.r, 0.01);
    EXPECT_NEAR(0.0, color.g, TEST_EPSILON);
    EXPECT_NEAR(0.0, color.b, TEST_EPSILON);
}

// Test: Diffuse with light at 45 degrees
TEST_F(MaterialShadeTest, DiffuseAngledLight) {
    // Light at 45 degrees
    glm::dvec3 lightDir = glm::normalize(glm::dvec3(0, -1, -1));
    auto* light = new DirectionalLight(scene.get(), lightDir, glm::dvec3(1, 1, 1));
    scene->add(light);

    Material m;
    m.setDiffuse(glm::dvec3(1.0, 1.0, 1.0));  // White diffuse

    Sphere sphere(scene.get(), &m);

    // Hit top of sphere
    ray r = make_ray(glm::dvec3(0, 5, 0), glm::dvec3(0, -1, 0));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // N = (0,1,0), L = normalize(0,1,1) = (0, 0.707, 0.707)
    // N·L = 0.707
    double expected = 1.0 / std::sqrt(2.0);
    EXPECT_NEAR(expected, color.r, 0.01);
}

// Test: Specular highlight at perfect reflection angle
TEST_F(MaterialShadeTest, SpecularHighlight) {
    // Light from above
    auto* light = new DirectionalLight(scene.get(),
                                        glm::dvec3(0, -1, 0),
                                        glm::dvec3(1, 1, 1));
    scene->add(light);

    Material m;
    m.setSpecular(glm::dvec3(1.0, 1.0, 1.0));
    m.setShininess(32.0);

    Sphere sphere(scene.get(), &m);

    // View from directly above (same as light direction for max specular)
    ray r = make_ray(glm::dvec3(0, 5, 0), glm::dvec3(0, -1, 0));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // Perfect specular reflection: R·V = 1, so specular = ks * 1^n = 1.0
    EXPECT_NEAR(1.0, color.r, 0.01);
}

// Test: Combined Phong model (emissive + ambient + diffuse + specular)
TEST_F(MaterialShadeTest, FullPhongModel) {
    scene->addAmbient(glm::dvec3(0.2, 0.2, 0.2));

    auto* light = new DirectionalLight(scene.get(),
                                        glm::dvec3(0, -1, 0),
                                        glm::dvec3(1, 1, 1));
    scene->add(light);

    Material m;
    m.setEmissive(glm::dvec3(0.1, 0.0, 0.0));
    m.setAmbient(glm::dvec3(0.1, 0.1, 0.1));
    m.setDiffuse(glm::dvec3(0.5, 0.0, 0.0));
    m.setSpecular(glm::dvec3(0.3, 0.3, 0.3));
    m.setShininess(32.0);

    Sphere sphere(scene.get(), &m);

    ray r = make_ray(glm::dvec3(0, 5, 0), glm::dvec3(0, -1, 0));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // Total should be: emissive + ambient + diffuse + specular
    // ke + ka*Ia + kd*(N·L) + ks*(R·V)^n
    // 0.1 + 0.1*0.2 + 0.5*1 + 0.3*1 = 0.1 + 0.02 + 0.5 + 0.3 = 0.92
    EXPECT_GT(color.r, 0.9);
    EXPECT_LT(color.r, 1.0);
}

// Test: Surface facing away from light gets no diffuse/specular
TEST_F(MaterialShadeTest, BackfaceLighting) {
    // Light from below (+Y pointing up)
    auto* light = new DirectionalLight(scene.get(),
                                        glm::dvec3(0, 1, 0),
                                        glm::dvec3(1, 1, 1));
    scene->add(light);

    Material m;
    m.setDiffuse(glm::dvec3(1.0, 1.0, 1.0));

    Sphere sphere(scene.get(), &m);

    // Hit top of sphere (normal points up, but light also points up = away)
    ray r = make_ray(glm::dvec3(0, 5, 0), glm::dvec3(0, -1, 0));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // N·L should be negative/zero, so no diffuse contribution
    EXPECT_NEAR(0.0, color.r, TEST_EPSILON);
}

// Test: Zero shininess (broad specular)
TEST_F(MaterialShadeTest, ZeroShininess) {
    auto* light = new DirectionalLight(scene.get(),
                                        glm::dvec3(0, -1, 0),
                                        glm::dvec3(1, 1, 1));
    scene->add(light);

    Material m;
    m.setSpecular(glm::dvec3(1.0, 1.0, 1.0));
    m.setShininess(0.0);  // x^0 = 1 for any x > 0

    Sphere sphere(scene.get(), &m);

    ray r = make_ray(glm::dvec3(0, 5, 0), glm::dvec3(0, -1, 0));
    isect i;
    sphere.intersectLocal(r, i);
    i.setObject(&sphere);

    glm::dvec3 color = m.shade(scene.get(), r, i);

    // With shininess 0, specular should be max (R·V)^0 = 1
    EXPECT_NEAR(1.0, color.r, 0.01);
}
