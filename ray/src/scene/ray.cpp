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

ray ray::refract(isect &i) {
  // NOTE: this function is chat generated. 
  // below is a comment of my work
  // a correct implemention is likely a mesh of the two
  glm::dvec3 N = i.getN();
  glm::dvec3 W_in = glm::normalize(this->d);
  double n1 = 1.0; // index of refraction of air
  double n2 = i.getMaterial().index(i); // index of refraction of material
  double n = n1 / n2;
  double cosI = -glm::dot(N, W_in);
  double sinT2 = n * n * (1.0 - cosI * cosI);
  if (sinT2 > 1.0) {
    // Total internal reflection
    return reflect(i);
  }
  double cosT = sqrt(1.0 - sinT2);
  glm::dvec3 T = (n * cosI - cosT) * N + n * W_in;
  ray refraction = ray(this->at(i), T, this->atten, ray::REFRACTION);
  refraction.epsilonOffset(T);
  return refraction;
}

// ray ray::refract(isect &i) {
//   glm::dvec3 N = i.getN();
//   glm::dvec3 W_in = glm::normalize(this->d);
  
//   // TODO: indicies of refraction
//   double n1 = 1.0; 
//   double n2 = i.getMaterial().index(i); 

//   if (n1 == n2) {
//     // no refraction, so just return the original ray
//     return *this;
//   }

//   double n = n1 / n2;

//   // computations
//   double cost1 = glm::dot(N, W_in); // W_in . N = ||W_in|| * ||N|| * cos(theta1) = cos(theta1) since W_in and N are normalized
//   // note: t1 will always be between 0 and 90 degrees, so cos(theta1) will always be positive. 
//   // if we get a negative value, it means the ray is INSIDE the object, so we need to flip the normal and 
//   // recompute cos(theta1) with the flipped normal.
//   if (cost1 < 0) {
//     N = -N;
//     cost1 = glm::dot(N, W_in);
//   }
//   // now, cos(theta1) will be positive
//   double t1 = acos(cost1);

//   if (t1 < RAY_EPSILON) {
//     // Ray is parallel to surface, so no refraction. Do reflection instead
//     return reflect(i);
//   }

//   double sint1 = sin(t1);
//   double sint2 = n * sint1; // Snell's law

//   if (sint2 > 1.0) {
//     // TODO: total internal reflection
//     return *this;
//   }

//   double t2 = asin(sint2);

// }

void ray::epsilonOffset(const glm::dvec3 &dir) {
  p += RAY_EPSILON * glm::normalize(dir);
}