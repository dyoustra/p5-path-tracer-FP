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

ray::ray(const ray &other) : p(other.p), d(other.d), atten(other.atten) {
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

void ray::reflect(isect &i) {
  // ray is INCOMING to i, we reflect and modify to become the OUTGOING reflected ray
  // r = 2(L . N)N - L  
  glm::dvec3 N = i.getN();
  glm::dvec3 L = glm::normalize(this->d);
  glm::dvec3 R = glm::normalize(L - 2.0 * glm::dot(L, N) * N);
  this->d = R; 
  this->p = this->at(i) + RAY_EPSILON * R; // move origin a bit to avoid self-intersection
  this->t = REFLECTION;
  this->atten *= i.getMaterial().kr(i); // attenuate by the reflective color
}

void ray::epsilonOffset(const glm::dvec3 &dir) {
  p += RAY_EPSILON * glm::normalize(dir);
}