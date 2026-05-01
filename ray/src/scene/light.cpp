#include <cmath>
#include <iostream>

#include "light.h"
#include <glm/glm.hpp>
#include <glm/gtx/io.hpp>

using namespace std;
extern bool debugMode;

double DirectionalLight::distanceAttenuation(const glm::dvec3 &) const {
  // distance to light is infinite, so f(di) goes to 0.  Return 1.
  return 1.0;
}

glm::dvec3 DirectionalLight::shadowAttenuation(const ray &previousRay, const glm::dvec3 &p, const isect &i) const {
  // create shadow ray from point to light source
  // previousRay is the previous segment in the shadow ray chain (starting with the causal ray)
  
  glm::dvec3 offsetDirection = previousRay.getDirection();
  if (previousRay.type() != ray::SHADOW) {
    offsetDirection = -offsetDirection;
  }
  ray shadowRay = getShadowRay(p, offsetDirection);
  isect shadowIsect;
  if (scene->intersect(shadowRay, shadowIsect)) {
    // shadowIsect populated
    // Portals are transparent to shadow rays
    if (shadowIsect.getObject() && !shadowIsect.getObject()->castsShadow()) {
      const isect shadowIsectRef = shadowIsect;
      return shadowAttenuation(shadowRay, shadowRay.at(shadowIsect.getT()), shadowIsectRef);
    }
    Material m = shadowIsect.getMaterial();
    if (m.Trans()) {
      // transmissive.
      // are we inside the object?
      bool inside = glm::dot(shadowRay.getDirection(), shadowIsect.getN()) > 0;
      glm::dvec3 transmittance = glm::dvec3(1.0, 1.0, 1.0);
      if (inside) {
        // calculate distance in object, then do kt^d
        double d = glm::length(shadowRay.at(shadowIsect.getT()) - p);
        transmittance = glm::dvec3(
            std::pow(m.kt(shadowIsect).r, d),
            std::pow(m.kt(shadowIsect).g, d),
            std::pow(m.kt(shadowIsect).b, d)
        );
      }
      const isect shadowIsectRef = shadowIsect;
      return transmittance * shadowAttenuation(shadowRay, shadowRay.at(shadowIsect.getT()), shadowIsectRef);
    } else {
      // not transmissive, in shadow
      return glm::dvec3(0.0, 0.0, 0.0);
    }
  } else {
    // no intersection, gone straight to light
    return glm::dvec3(1.0, 1.0, 1.0);
  }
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

glm::dvec3 PointLight::shadowAttenuation(const ray &previousRay, const glm::dvec3 &p, const isect &i) const {
  // create shadow ray from point to light source
  // previousRay is the previous segment in the shadow ray chain (starting with the causal ray)
  
  glm::dvec3 offsetDirection = previousRay.getDirection();
  if (previousRay.type() != ray::SHADOW) {
    offsetDirection = -offsetDirection;
  }
  ray shadowRay = getShadowRay(p, offsetDirection);
  double light_to_point_distance = glm::length(this->position - p);
  // shadowRay.getDirection() is normalized, so prolly dont need to divide by length
  double max_t = light_to_point_distance / glm::length(shadowRay.getDirection());
  isect shadowIsect;
  if (scene->intersect(shadowRay, shadowIsect)) {
    if (shadowIsect.getT() > max_t) {
      // shadow ray hits light before reaching object
      return glm::dvec3(1.0, 1.0, 1.0);
    }

    // Portals are transparent to shadow rays
    if (shadowIsect.getObject() && !shadowIsect.getObject()->castsShadow()) {
      const isect shadowIsectRef = shadowIsect;
      return shadowAttenuation(shadowRay, shadowRay.at(shadowIsect.getT()), shadowIsectRef);
    }

    // shadowIsect populated
    Material m = shadowIsect.getMaterial();
    if (m.Trans()) {
      bool inside = glm::dot(shadowRay.getDirection(), shadowIsect.getN()) > 0;
      glm::dvec3 transmittance = glm::dvec3(1.0, 1.0, 1.0);
      glm::dvec3 color = shadowAttenuation(shadowRay, shadowRay.at(shadowIsect.getT()), shadowIsect);
      if (inside) {
        // calculate distance in object, then do kt^d
        double d = glm::length(shadowRay.at(shadowIsect.getT()) - p);
        transmittance = glm::dvec3(
            std::pow(m.kt(shadowIsect).r, d),
            std::pow(m.kt(shadowIsect).g, d),
            std::pow(m.kt(shadowIsect).b, d)
        );
        color *= transmittance;
        if (m.Emis()) {
          // see TraceRay() for math derivation
          color += m.ke(shadowIsect) * d;
        }
      }
      return color;
    } else {
      // not transmissive, in shadow
      return glm::dvec3(0.0, 0.0, 0.0);
    }
  } else {
    // no intersection, gone straight to light
    return glm::dvec3(1.0, 1.0, 1.0);
  }
}


/*** PATH TRACING STUFF */
LightSample DirectionalLight::sampleLi(const glm::dvec3& P, const glm::dvec2& /*u*/) const {
  LightSample ls;
  ls.wi = -orientation;                // P -> "infinity in the light direction"
  ls.Li = color;                       // no distance falloff
  ls.pdf = 1.0;                        // delta — caller skips MIS
  ls.p_light = P + 1e30 * ls.wi;       // shadow ray goes "to infinity"
  return ls;
}
double DirectionalLight::pdfLi(const glm::dvec3& /*P*/, const glm::dvec3& /*wi*/) const { return 0.0; }
bool   DirectionalLight::isDelta() const { return true; }

LightSample PointLight::sampleLi(const glm::dvec3& P, const glm::dvec2& /*u*/) const {
  LightSample ls;
  glm::dvec3 d = position - P;
  ls.wi = glm::normalize(d);
  ls.Li = color * distanceAttenuation(P);  // inverse-square (or whatever the existing falloff is)
  ls.pdf = 1.0;                            // delta
  ls.p_light = position;                   // shadow ray endpoint = the actual point
  return ls;
}
double PointLight::pdfLi(const glm::dvec3& /*P*/, const glm::dvec3& /*wi*/) const { return 0.0; }
bool   PointLight::isDelta() const { return true; }
