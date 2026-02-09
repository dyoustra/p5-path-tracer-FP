#include "ray.h"
#include "../ui/TraceUI.h"
#include "material.h"
#include "scene.h"


const Material &isect::getMaterial() const {
  return material ? *material : obj->getMaterial();
}

ray::ray(const glm::dvec3 &pp, const glm::dvec3 &dd, const glm::dvec3 &w,
         RayType tt)
    : p(pp), d(dd), atten(w), t(tt) {
  TraceUI::addRay(ray_thread_id);
}

ray::ray(const ray &other) : p(other.p), d(other.d), atten(other.atten), t(other.t) {
  TraceUI::addRay(ray_thread_id);
}

ray::~ray() {}

ray &ray::operator=(const ray &other) {
  p = other.p;
  d = other.d;
  atten = other.atten;
  t = other.t;
  return *this;
}

glm::dvec3 ray::at(const isect &i) const { return at(i.getT()); }

thread_local unsigned int ray_thread_id = 0;

ray ray::reflect(isect &i) {
  glm::dvec3 N = i.getN();
  glm::dvec3 W_in = glm::normalize(this->d);
  // now compute I - (2 * nn^T), which will be a 3x3 matrix 
  glm::mat3x3 reflectMat = glm::mat3x3(1.0);
  reflectMat -= (2.0 * glm::outerProduct(N, N));
  // apply the reflection matrix to the incoming ray direction
  glm::dvec3 R = reflectMat * W_in; 
  ray reflection = ray(this->at(i), R, this->atten, ray::REFLECTION);
  reflection.epsilonOffset(R);
  return reflection;
}

void ray::epsilonOffset(const glm::dvec3 &dir) {
  p += RAY_EPSILON * glm::normalize(dir);
}