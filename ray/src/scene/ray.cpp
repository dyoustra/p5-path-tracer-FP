#include "ray.h"

#include <cmath>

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

double ray::getDistanceInObject() const {
  return 0.0;
}

ray ray::reflect(isect &i) {
  // returns a relection of the ray at the i intersection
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

ray ray::refract(isect &i) {
  // returns the refraction of the ray at the i intersection
  /*
  From a conversation with chat:
    When light crosses boundary:

      Tangential component scales by η

      Because wave phase continuity forces this.

      Normal component changes to satisfy Snell’s law

    So,
    t = η d + (η cosθ1 − cosθ2) n
    where η = n1/n2, and θ1 and θ2 are the angles of incidence and refraction, respectively.
  */

  // gather variables
  glm::dvec3 N = glm::normalize(i.getN());
  glm::dvec3 W_in = glm::normalize(this->d);
  double n1 = 1.0;  // assume coming from air
  double n2 = i.getMaterial().index(i);

  // orient correctly
  if (glm::dot(W_in, N) > 0) {
    // exiting the material, so swap n1/n2 and flip normal
    std::swap(n1, n2);
    N = -N;
  }

  // gather more variables
  assert(n2 > 0);
  double n = n1 / n2;
  double cos_T1 = -glm::dot(W_in, N);  // compute AFTER orienting normal

  // special cases: n1 == n2 || cosT1 == 1 (perpendicular incidence)
  if ((std::fabs(n1 - n2) < RAY_EPSILON) || (std::fabs(cos_T1 - 1) < RAY_EPSILON)) {
    // no refraction, just return the same ray
    ray r = ray(this->at(i), W_in, this->atten, ray::REFRACTION);
    r.epsilonOffset(W_in);
    return r;
  }

  // special case: total internal reflection
  if ((n * n * (1 - cos_T1 * cos_T1)) > 1.0) {  // convince yourself that n^2(1 - cos_T1^2) <==> nsin_T1 > 1 <==> n1sin(T1)/n2 > 1
    // total internal reflection: treat like a reflection instead
    glm::dvec3 R = glm::normalize(W_in - 2.0 * glm::dot(W_in, N) * N);
    ray r = ray(this->at(i), R, this->atten, ray::REFLECTION);
    r.epsilonOffset(R);
    return r;
  }

  // compute direction
  // note: t = nW_in + (ncos_T1 − cos_T2)N (physics from chat lol)
  double sin2_T2 = n * n * (1 - cos_T1 * cos_T1);
  double cos_T2 = sqrt(1 - sin2_T2);
  glm::dvec3 T = glm::normalize(n * W_in + (n * cos_T1 - cos_T2) * N);

  // return
  ray refraction = ray(this->at(i), T, this->atten, ray::REFRACTION);
  refraction.epsilonOffset(T);
  return refraction;
}

void ray::epsilonOffset(const glm::dvec3 &dir) {
  p += RAY_EPSILON * glm::normalize(dir);
}