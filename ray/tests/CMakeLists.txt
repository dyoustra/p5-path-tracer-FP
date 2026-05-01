cmake_minimum_required(VERSION 3.16)

# Fetch Google Test
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Source directories
# Use CMAKE_CURRENT_SOURCE_DIR (the dir of *this* CMakeLists.txt) so the path
# resolves regardless of how cmake is invoked. CMAKE_SOURCE_DIR is the top
# level cmake found, which when configuring from tests/build is `tests/`.
set(RAY_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# Gather source files for ray_lib (excluding main.cpp and ui/)
file(GLOB RAY_SCENE_SOURCES ${RAY_SRC_DIR}/scene/*.cpp ${RAY_SRC_DIR}/scene/*.cc)
file(GLOB RAY_OBJECTS_SOURCES ${RAY_SRC_DIR}/SceneObjects/*.cpp)
file(GLOB RAY_PARSER_SOURCES ${RAY_SRC_DIR}/parser/*.cpp)
file(GLOB RAY_FILEIO_SOURCES ${RAY_SRC_DIR}/fileio/*.cpp ${RAY_SRC_DIR}/fileio/*.cc)
file(GLOB RAY_ROOT_SOURCES ${RAY_SRC_DIR}/*.cpp)

# Remove main.cpp from root sources
list(FILTER RAY_ROOT_SOURCES EXCLUDE REGEX ".*main\\.cpp$")

set(RAY_LIB_SOURCES
    ${RAY_SCENE_SOURCES}
    ${RAY_OBJECTS_SOURCES}
    ${RAY_PARSER_SOURCES}
    ${RAY_FILEIO_SOURCES}
    ${RAY_ROOT_SOURCES}
)

# Create library from ray tracer sources (without UI)
add_library(ray_lib STATIC ${RAY_LIB_SOURCES})
target_include_directories(ray_lib PUBLIC ${RAY_SRC_DIR})
target_include_directories(ray_lib SYSTEM PUBLIC ${RAY_SRC_DIR}/libs)
target_compile_features(ray_lib PUBLIC cxx_std_17)
# Match main project's GLM defines (see ray/cmake/glm.cmake)
target_compile_definitions(ray_lib PUBLIC
    GLM_ENABLE_EXPERIMENTAL
    GLM_FORCE_SIZE_FUNC=1
    GLM_FORCE_RADIANS=1)

# Link dependencies
find_package(PNG REQUIRED)
find_package(ZLIB REQUIRED)
target_link_libraries(ray_lib PUBLIC ${PNG_LIBRARIES} ${ZLIB_LIBRARIES})
target_include_directories(ray_lib PUBLIC ${PNG_INCLUDE_DIRS} ${ZLIB_INCLUDE_DIRS})

# Test sources
set(TEST_SOURCES
    test_stubs.cpp
    geometry/test_sphere.cpp
    geometry/test_box.cpp
    geometry/test_cylinder.cpp
    geometry/test_cone.cpp
    geometry/test_trimesh.cpp
    shading/test_material_shade.cpp
    shading/test_point_light.cpp
    shading/test_directional_light.cpp
    bsdf/test_lambertian.cpp
    bsdf/test_specular.cpp
    bsdf/test_dielectric.cpp
    bsdf/test_conductor.cpp
    bsdf/test_rough_dielectric.cpp
    # integration/test_integration.cpp  # disabled: references removed RayTracer::getPixel API
)

# Define scenes directory for integration tests
# Go up from ray/ to p1-ray-tracer/ then into scenes/.legacyformat/
set(SCENES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../scenes/.legacyformat")

# Create test executable
add_executable(ray_tests ${TEST_SOURCES})
target_link_libraries(ray_tests PRIVATE ray_lib GTest::gtest_main)
target_include_directories(ray_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Pass scenes directory path to integration tests
target_compile_definitions(ray_tests PRIVATE SCENES_DIR="${SCENES_DIR}")

# Enable CMake's test discovery
include(GoogleTest)
gtest_discover_tests(ray_tests)
