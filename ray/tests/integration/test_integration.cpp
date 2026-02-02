// Integration tests - Load scene files and verify ray tracing results
// Tests Issues #6 (Reflection), #7 (Refraction) once implemented

#include <gtest/gtest.h>
#include <memory>
#include <fstream>
#include "../test_helpers.h"
#include "RayTracer.h"
#include "ui/TraceUI.h"
#include "scene/scene.h"

// Test implementation of TraceUI for integration tests
class TestTraceUI : public TraceUI {
public:
    TestTraceUI() {
        m_nDepth = 5;  // Allow recursion for reflection/refraction tests
    }

    int run() override { return 0; }

    void alert(const std::string& msg) override {
        lastAlert = msg;
    }

    std::string lastAlert;
};

class IntegrationTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create test UI and raytracer
        testUI = std::make_unique<TestTraceUI>();
        raytracer = std::make_unique<RayTracer>();

        // Set global traceUI pointer
        extern TraceUI* traceUI;
        originalTraceUI = traceUI;
        traceUI = testUI.get();

        testUI->setRayTracer(raytracer.get());
    }

    void TearDown() override {
        extern TraceUI* traceUI;
        traceUI = originalTraceUI;
    }

    bool loadScene(const std::string& filename) {
        std::string fullPath = std::string(SCENES_DIR) + "/" + filename;
        return raytracer->loadScene(fullPath.c_str());
    }

    // Trace a single ray and return its color
    glm::dvec3 traceRayAt(double x, double y) {
        if (!raytracer->sceneLoaded()) return glm::dvec3(0);

        raytracer->traceSetup(100, 100);  // Small buffer for testing
        return raytracer->tracePixel(int(x * 100), int(y * 100));
    }

    std::unique_ptr<TestTraceUI> testUI;
    std::unique_ptr<RayTracer> raytracer;
    TraceUI* originalTraceUI = nullptr;
};

// Test: Scene loads successfully
TEST_F(IntegrationTest, LoadSphereScene) {
    ASSERT_TRUE(loadScene("sphere.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

// Test: Scene with multiple spheres loads
TEST_F(IntegrationTest, LoadSpheresScene) {
    ASSERT_TRUE(loadScene("spheres.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

// Test: Tracing produces non-black pixels on objects
TEST_F(IntegrationTest, TraceProducesColor) {
    ASSERT_TRUE(loadScene("sphere.ray"));

    // Trace at center of image (should hit the sphere)
    glm::dvec3 color = traceRayAt(0.5, 0.5);

    // Should not be pure black (sphere should be lit)
    double brightness = color.r + color.g + color.b;
    EXPECT_GT(brightness, 0.01) << "Center pixel should not be black";
}

// Test: Background pixels are dark
TEST_F(IntegrationTest, BackgroundIsDark) {
    ASSERT_TRUE(loadScene("sphere.ray"));

    // Trace at corner (should miss sphere, hit background)
    glm::dvec3 color = traceRayAt(0.0, 0.0);

    // Background should be black or near-black
    double brightness = color.r + color.g + color.b;
    EXPECT_LT(brightness, 0.1) << "Corner pixel should be dark (background)";
}

// Test: Invalid scene file returns false
TEST_F(IntegrationTest, LoadNonexistentSceneFails) {
    EXPECT_FALSE(loadScene("nonexistent_scene.ray"));
    EXPECT_FALSE(raytracer->sceneLoaded());
}

// Test: Cylinder scene loads and traces
TEST_F(IntegrationTest, LoadCylinderScene) {
    ASSERT_TRUE(loadScene("cylinder.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());

    // Trace center
    glm::dvec3 color = traceRayAt(0.5, 0.5);
    EXPECT_GT(color.r + color.g + color.b, 0.0);
}

// Test: Cone scene loads and traces
TEST_F(IntegrationTest, LoadConeScene) {
    ASSERT_TRUE(loadScene("cone.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());

    // Trace center
    glm::dvec3 color = traceRayAt(0.5, 0.5);
    EXPECT_GT(color.r + color.g + color.b, 0.0);
}

// ============================================================================
// Reflection Tests - GitHub Issue #6
// ============================================================================

TEST_F(IntegrationTest, ReflectionSceneLoads) {
    ASSERT_TRUE(loadScene("reflection.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

// Once reflection is implemented, this test verifies mirror surfaces reflect
TEST_F(IntegrationTest, ReflectionProducesNonBlack) {
    ASSERT_TRUE(loadScene("reflection.ray"));

    // Trace center - with reflection implemented, mirrors should show color
    glm::dvec3 color = traceRayAt(0.5, 0.5);

    // TODO: This will fail until Issue #6 is implemented
    // Once working, reflected surfaces should produce non-black pixels
    EXPECT_GT(color.r + color.g + color.b, 0.0)
        << "Reflection not yet implemented (Issue #6)";
}

// ============================================================================
// Refraction Tests - GitHub Issue #7
// ============================================================================

TEST_F(IntegrationTest, TransparencySceneLoads) {
    ASSERT_TRUE(loadScene("trans.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

// Once refraction is implemented, this verifies transparent objects work
TEST_F(IntegrationTest, RefractionProducesNonBlack) {
    ASSERT_TRUE(loadScene("trans.ray"));

    glm::dvec3 color = traceRayAt(0.5, 0.5);

    // TODO: This will fail until Issue #7 is implemented
    EXPECT_GT(color.r + color.g + color.b, 0.0)
        << "Refraction not yet implemented (Issue #7)";
}
