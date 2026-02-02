// Stub implementations for OpenGL/UI functions not needed in tests
#include "scene/scene.h"
#include "scene/light.h"
#include "scene/bbox.h"
#include "scene/cubeMap.h"
#include "SceneObjects/Sphere.h"
#include "SceneObjects/Box.h"
#include "SceneObjects/Cylinder.h"
#include "SceneObjects/Cone.h"
#include "SceneObjects/Square.h"
#include "SceneObjects/trimesh.h"
#include "ui/TraceUI.h"
#include "fileio/images.h"

// Global traceUI pointer needed by RayTracer - stub for tests
TraceUI* traceUI = nullptr;

// TraceUI static members
bool TraceUI::m_debug = false;
int TraceUI::rayCount[MAX_THREADS] = {0};
int TraceUI::m_threads = 1;

// TraceUI constructor/destructor (base class)
TraceUI::TraceUI() {}
TraceUI::~TraceUI() {}

// TraceUI methods that need implementations
void TraceUI::setCubeMap(CubeMap* cm) { cubemap.reset(cm); }
bool TraceUI::matchCubemapFiles(const std::string&, std::string[6], std::string&) { return false; }
void TraceUI::loadFromJson(const char*) {}
void TraceUI::smartLoadCubemap(const std::string&) {}

// Stub GL drawing methods - these are not used in unit tests
void Geometry::glDraw(int, bool, bool) const {}
void SceneObject::glDraw(int, bool, bool) const {}
void Sphere::glDrawLocal(int, bool, bool) const {}
void Box::glDrawLocal(int, bool, bool) const {}
void Cylinder::glDrawLocal(int, bool, bool) const {}
void Cone::glDrawLocal(int, bool, bool) const {}
void Square::glDrawLocal(int, bool, bool) const {}
void Trimesh::glDrawLocal(int, bool, bool) const {}
void DirectionalLight::glDrawLight() const {}
void DirectionalLight::glDrawLight(unsigned int) const {}
void PointLight::glDrawLight() const {}
void PointLight::glDrawLight(unsigned int) const {}
void Scene::glDraw(int, bool, bool) const {}

// BoundingBox stubs
BoundingBox::BoundingBox() : bmin(glm::dvec3(0)), bmax(glm::dvec3(0)), bEmpty(true) {}
void BoundingBox::merge(const BoundingBox&) {}
bool BoundingBox::intersect(const ray&, double&, double&) const { return false; }

// Image loading stub - not needed for unit tests
std::vector<uint8_t> readImage(const char*, int&, int&) { return {}; }
