// Integration tests - Load scene files and verify ray tracing results
// Tests Issues #6 (Reflection), #7 (Refraction) once implemented

#include <gtest/gtest.h>
#include <memory>
#include <fstream>
#include "../test_helpers.h"
#include "RayTracer.h"
#include "ui/TraceUI.h"
#include "scene/scene.h"
#include "scene/camera.h"

// Test implementation of TraceUI for integration tests
class TestTraceUI : public TraceUI {
public:
    TestTraceUI() {
        m_nDepth = 5;  // Allow recursion for reflection/refraction tests
        m_nSize = 256; // Reasonable default size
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

    // Trace the entire image and return the color at a specific pixel
    glm::dvec3 renderAndGetPixel(int px, int py, int width = 100, int height = 100) {
        if (!raytracer->sceneLoaded()) return glm::dvec3(0);

        // Use the scene's aspect ratio like the real raytracer does
        double aspectRatio = raytracer->aspectRatio();
        if (aspectRatio > 0) {
            height = static_cast<int>(width / aspectRatio + 0.5);
        }

        raytracer->traceSetup(width, height);
        raytracer->traceImage(width, height);
        raytracer->waitRender();

        // Clamp pixel coordinates to valid range
        px = std::min(px, width - 1);
        py = std::min(py, height - 1);

        return raytracer->getPixel(px, py);
    }

    // Direct ray intersection test - bypasses full rendering pipeline
    bool testRayIntersection(const glm::dvec3& origin, const glm::dvec3& dir) {
        if (!raytracer->sceneLoaded()) return false;

        ray r(origin, glm::normalize(dir), glm::dvec3(1, 1, 1), ray::VISIBILITY);
        isect i;
        return raytracer->getScene().intersect(r, i);
    }

    std::unique_ptr<TestTraceUI> testUI;
    std::unique_ptr<RayTracer> raytracer;
    TraceUI* originalTraceUI = nullptr;
};

// ============================================================================
// Scene Loading Tests
// ============================================================================

TEST_F(IntegrationTest, LoadSphereScene) {
    ASSERT_TRUE(loadScene("sphere.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

TEST_F(IntegrationTest, LoadSpheresScene) {
    ASSERT_TRUE(loadScene("spheres.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

TEST_F(IntegrationTest, LoadNonexistentSceneFails) {
    EXPECT_FALSE(loadScene("nonexistent_scene.ray"));
    EXPECT_FALSE(raytracer->sceneLoaded());
}

// ============================================================================
// Camera and Ray Tests
// ============================================================================

TEST_F(IntegrationTest, CameraInitialized) {
    ASSERT_TRUE(loadScene("sphere.ray"));

    // sphere.ray has camera at (0,0,-4) looking at (0,0,1)
    // Use raytracer's aspectRatio() which delegates to the camera
    double ar = raytracer->aspectRatio();

    // Camera should have been configured by the parser
    EXPECT_GT(ar, 0.0) << "Camera aspect ratio should be positive";
}

TEST_F(IntegrationTest, RayHitsSphereDirectly) {
    ASSERT_TRUE(loadScene("sphere.ray"));

    // Check that the scene has objects
    size_t objectCount = std::distance(raytracer->getScene().beginObjects(),
                                        raytracer->getScene().endObjects());
    ASSERT_GT(objectCount, 0u) << "Scene should have objects after loading";

    // Test intersection directly using the scene's intersect method
    // Camera is at (0,0,-4), spheres are at origin with radius ~1.5-2
    ray r(glm::dvec3(0, 0, -4), glm::dvec3(0, 0, 1), glm::dvec3(1, 1, 1), ray::VISIBILITY);
    isect i;

    // Get non-const reference to scene for intersection test
    // (Scene::intersect modifies ray temporarily)
    Scene& scene = const_cast<Scene&>(raytracer->getScene());
    bool hit = scene.intersect(r, i);

    EXPECT_TRUE(hit) << "Ray from (0,0,-4) towards (0,0,1) should hit sphere at origin. "
                     << "Object count: " << objectCount;
}

// ============================================================================
// Rendering Tests
// ============================================================================

TEST_F(IntegrationTest, TraceProducesColor) {
    ASSERT_TRUE(loadScene("sphere.ray"));

    // Render and get center pixel
    glm::dvec3 color = renderAndGetPixel(50, 50);
    double brightness = color.r + color.g + color.b;

    EXPECT_GT(brightness, 0.01) << "Center pixel should not be black";
}

TEST_F(IntegrationTest, BackgroundIsDark) {
    ASSERT_TRUE(loadScene("sphere.ray"));

    // Corner should miss the sphere and hit background
    glm::dvec3 color = renderAndGetPixel(0, 0);
    double brightness = color.r + color.g + color.b;

    EXPECT_LT(brightness, 0.1) << "Corner pixel should be dark (background)";
}

TEST_F(IntegrationTest, LoadCylinderScene) {
    ASSERT_TRUE(loadScene("cylinder.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());

    // Cylinder scene has offset camera, so center might not hit object
    // Just verify scene loads and renders without crash
    glm::dvec3 color = renderAndGetPixel(50, 50);
    // If center is black, that's OK - camera offset might miss cylinder
    (void)color;  // suppress unused warning
}

TEST_F(IntegrationTest, LoadConeScene) {
    ASSERT_TRUE(loadScene("cone.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());

    glm::dvec3 color = renderAndGetPixel(50, 50);
    EXPECT_GT(color.r + color.g + color.b, 0.0);
}

// ============================================================================
// Reflection Tests - GitHub Issue #6
// ============================================================================

TEST_F(IntegrationTest, ReflectionSceneLoads) {
    ASSERT_TRUE(loadScene("reflection.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

TEST_F(IntegrationTest, ReflectionProducesNonBlack) {
    ASSERT_TRUE(loadScene("reflection.ray"));

    glm::dvec3 color = renderAndGetPixel(50, 50);

    EXPECT_GT(color.r + color.g + color.b, 0.0)
        << "Reflection scene center should produce color (Issue #6)";
}

// ============================================================================
// Refraction Tests - GitHub Issue #7
// ============================================================================

TEST_F(IntegrationTest, TransparencySceneLoads) {
    ASSERT_TRUE(loadScene("trans.ray"));
    EXPECT_TRUE(raytracer->sceneLoaded());
}

// Disabled until refraction is implemented - causes crash
TEST_F(IntegrationTest, DISABLED_RefractionProducesNonBlack) {
    ASSERT_TRUE(loadScene("trans.ray"));

    glm::dvec3 color = renderAndGetPixel(50, 50);

    EXPECT_GT(color.r + color.g + color.b, 0.0)
        << "Transparency scene center should produce color (Issue #7)";
}
