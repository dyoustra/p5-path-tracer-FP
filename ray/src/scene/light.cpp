#include <cmath>
#include <iostream>

#include "light.h"
#include <glm/glm.hpp>
#include <glm/gtx/io.hpp>

using namespace std;

double DirectionalLight::distanceAttenuation(const glm::dvec3 &) const {
  // distance to light is infinite, so f(di) goes to 0.  Return 1.
  return 1.0;
}

glm::dvec3 DirectionalLight::shadowAttenuation(const ray &r,
                                               const glm::dvec3 &p) const {
  // returns the factor by which the light is attenuated due to shadows from DIRECTIONAL lights
  // NOTE: i dont use r at all in this function...this may not be correct.

  ray shadowRay = get_shadow_ray(p); 
  isect i; 
  if (scene->intersect(shadowRay, i)) {
    const Material& m = i.getMaterial();
    return m.Trans() ? m.kt(i) : glm::dvec3(0.0, 0.0, 0.0); // in shadow, unless it's transmissive, then it's the transmissive color
  }
  return glm::dvec3(1.0, 1.0, 1.0);
}

glm::dvec3 DirectionalLight::getColor() const { return color; }

glm::dvec3 DirectionalLight::getDirection(const glm::dvec3 &) const {
  return -orientation;
}

double PointLight::distanceAttenuation(const glm::dvec3 &P) const {
  double distance = glm::length(position - P);
  return min(
      1.0,
      1.0 / (constantTerm + linearTerm * distance +
             quadraticTerm * distance * distance));
}

glm::dvec3 PointLight::getColor() const { return color; }

glm::dvec3 PointLight::getDirection(const glm::dvec3 &P) const {
  // returns the direction from P to the light source
  return glm::normalize(position - P);
}

glm::dvec3 PointLight::shadowAttenuation(const ray &r, const glm::dvec3 &p) const {
  // create a shadow ray from p to the light 
  ray shadowRay = get_shadow_ray(p);
  double light_distance = glm::length(this->position - p); // distance from point to light
  double max_t = light_distance / glm::length(shadowRay.getDirection());
  isect i;

  if (scene->intersect(shadowRay, i)) {
    if (i.getT() < max_t) {
      // intersection is between point and light, not after the light source
      const Material& m = i.getMaterial();
      return m.Trans() ? m.kt(i) : glm::dvec3(0.0, 0.0, 0.0); // in shadow, unless it's transmissive, then it's the transmissive color
    }
  }

  return glm::dvec3(1.0, 1.0, 1.0);                          
}

#define VERBOSE 0

