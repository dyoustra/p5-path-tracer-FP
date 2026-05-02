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

DiffuseAreaLight::DiffuseAreaLight(Scene* s, const SceneObject* shp)
    : Light(s, shp->getMaterial().ke(isect{})), shape(shp) {
  const auto& T = shp->getTransform();
  worldNormal = T.localToGlobalCoordsNormal(glm::dvec3(0, 0, 1));

  glm::dvec3 p00 = T.localToGlobalCoords(glm::dvec3(-0.5, -0.5, 0));
  glm::dvec3 p10 = T.localToGlobalCoords(glm::dvec3( 0.5, -0.5, 0));
  glm::dvec3 p01 = T.localToGlobalCoords(glm::dvec3(-0.5,  0.5, 0));
  worldArea = glm::length(glm::cross(p10 - p00, p01 - p00));
}

LightSample DiffuseAreaLight::sampleLi(const glm::dvec3& P, const glm::dvec2& u) const {
  LightSample ls;

  // 1) uniform sample on local Square -> world
  glm::dvec3 local_p(u.x - 0.5, u.y - 0.5, 0.0);
  ls.p_light = shape->getTransform().localToGlobalCoords(local_p);

  // 2) direction from P to sampled point
  glm::dvec3 d = ls.p_light - P;
  double d2 = glm::dot(d, d);
  if (d2 < RAY_EPSILON * RAY_EPSILON) { ls.pdf = 0.0; return ls; }
  ls.wi = d / std::sqrt(d2);

  // 3) one-sided: zero contribution from the back face
  double cosThetaL = glm::dot(worldNormal, -ls.wi);
  if (cosThetaL <= 0.0) { ls.pdf = 0.0; return ls; }

  // 4) area pdf -> solid-angle pdf
  ls.pdf = (1.0 / worldArea) * d2 / cosThetaL;

  // 5) Li from material (UV pass-through for textured emission)
  isect lightIsect;
  lightIsect.setUVCoordinates(u);
  ls.Li = shape->getMaterial().ke(lightIsect);

  return ls;
}

double DiffuseAreaLight::pdfLi(const glm::dvec3& P, const glm::dvec3& wi) const {
  // Cast a ray from P along wi against the shape only.
  ray r(P + RAY_EPSILON * wi, wi, glm::dvec3(1.0), ray::SHADOW);
  isect i;
  if (!shape->intersect(r, i)) return 0.0;

  glm::dvec3 p_light = r.at(i.getT());
  double d2 = glm::dot(p_light - P, p_light - P);
  double cosThetaL = std::abs(glm::dot(i.getN(), -wi));
  if (cosThetaL == 0.0) return 0.0;

  return (1.0 / worldArea) * d2 / cosThetaL;
}

  glm::dvec3 DiffuseAreaLight::shadowAttenuation(const ray& causal_r, const glm::dvec3& P, const isect& /*iAtP*/) const {
  // Build a shadow ray from P toward a representative point on the light.
  // We use the center; for area lights the *sampled* p_light is what NEE actually wants,
  // but the existing shadowAttenuation API doesn't carry it. Sampling-aware visibility
  // should move into the integrator (sampleDirect) at some point. Also, transmissive objects are currently unsupported on area lights.
  glm::dvec3 center = shape->getTransform().localToGlobalCoords(glm::dvec3(0, 0, 0));
  glm::dvec3 dir = glm::normalize(center - P);
  glm::dvec3 origin = P + RAY_EPSILON * 100.0 * dir;
  ray shadowRay(origin, dir, glm::dvec3(1.0), ray::SHADOW);

  isect i;
  if (!scene->intersect(shadowRay, i)) return glm::dvec3(1.0);
  // Hit something: if it IS the light's own shape, treat as unblocked
  if (i.getObject() == shape) return glm::dvec3(1.0);
  return glm::dvec3(0.0);
}

// --- Whitted-side stubs (unused in PT, required by pure-virtual base) ---
double     DiffuseAreaLight::distanceAttenuation(const glm::dvec3&) const { return 1.0; }
glm::dvec3 DiffuseAreaLight::getColor() const { return color; }
glm::dvec3 DiffuseAreaLight::getDirection(const glm::dvec3& P) const {
  // Direction from P to a representative point (the center of the square)
  glm::dvec3 center = shape->getTransform().localToGlobalCoords(glm::dvec3(0, 0, 0));
  return glm::normalize(center - P);
}