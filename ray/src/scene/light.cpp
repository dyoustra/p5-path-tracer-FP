#include <cmath>
#include <iostream>

#include "light.h"
#include <glm/glm.hpp>
#include <glm/gtx/io.hpp>

using namespace std;
extern bool debugMode;

const double Light::getDistanceInObject(Scene* scene, const ray &r, const isect &entry) const {
  // returns the distance that ray r travels in the object after entering it at entry
  // does not consider overlapping objects
  
  // check if we're already inside the object...
  if (debugMode) {
    cout << "Checking distance in object for ray: " << r.getPosition() << " + t * " << r.getDirection() << endl;
    cout << "Entry point: " << r.at(entry.getT()) << endl;
  }

  bool inside = glm::dot(r.getDirection(), entry.getN()) < 0;

  isect exit;
  ray r_inside = r; // copy ray
  r_inside.setPosition(r.at(entry.getT())); 
  if (debugMode) {
    cout << "Ray inside object starts at: " << r_inside.getPosition() << endl;
  }
  r_inside.epsilonOffset(r.getDirection());
  if (scene->intersect(r_inside, exit)) {
    if (exit.getObject() == entry.getObject()) {
      /*
        origin = entry point + epsilon offset in direction ray
        point = origin + t * direction 
        distance = ||point - origin|| = ||t * direction|| = t * ||direction|| = t (since direction is normalized)
      */
      return exit.getT();
    }
  }
  if (debugMode) {
    cout << "No exit intersection found for ray inside object." << endl;
  }
  return 0; // no exit intersection, so no distance traveled in object
}

const double Light::getDistanceInObject(Scene* scene, const ray &r, const isect &entry, bool inside) const {
  // returns the distance that ray r travels in the object after entering it at entry
  // does not consider overlapping objects
  
  // check if we're already inside the object...
  if (debugMode) {
    cout << "(getDistance) entry point: " << r.at(entry.getT()) << endl;
  }

  if (inside) {
    if (debugMode) {
      cout << "(getDistance) causal ray is already inside the object" << endl;
    }
  }

  isect exit;
  ray r_inside = ray(r); // copy ray
  r_inside.setPosition(r.at(entry.getT())); 
  r_inside.epsilonOffset(r.getDirection());
  if (debugMode) {
    cout << "(getDistance) inside ray starts at: " << r_inside.getPosition() << endl;
  }
  if (scene->intersect(r_inside, exit)) {
    if (exit.getObject() == entry.getObject()) {
      /*
        origin = entry point + epsilon offset in direction ray
        point = origin + t * direction 
        distance = ||point - origin|| = ||t * direction|| = t * ||direction|| = t (since direction is normalized)
      */
      return exit.getT();
    }
    if (debugMode) {
      cout << "(getDistance) intersection found but with different object: " << exit.getObject() << endl;
    }
  } else {
    if (debugMode) {
      cout << "(getDistance) no exit intersection found for ray inside object." << endl;
    }
  }
  return 0; // no exit intersection, so no distance traveled in object
}

double DirectionalLight::distanceAttenuation(const glm::dvec3 &) const {
  // distance to light is infinite, so f(di) goes to 0.  Return 1.
  return 1.0;
}

glm::dvec3 DirectionalLight::shadowAttenuation(const ray &r, const glm::dvec3 &p) const {
  // returns the factor by which the light is attenuated due to shadows from DIRECTIONAL lights
  // since this is a directional light, the shadow ray is just from the point in the direction of the light
  ray shadowRay = getShadowRay(p, r); 
  isect i; 
  glm::dvec3 atten = glm::dvec3(1.0, 1.0, 1.0);

  if (scene->intersect(shadowRay, i)) {
    // calculate kt^d for transmissive objects
    double d = getDistanceInObject(scene, shadowRay, i);
    const Material& m = i.getMaterial();
    if (!m.Trans()) {
      return glm::dvec3(0.0, 0.0, 0.0); 
    }
    if (d > RAY_EPSILON) {
      glm::dvec3 transmittance = glm::dvec3(
          std::pow(m.kt(i).r, d),
          std::pow(m.kt(i).g, d),
          std::pow(m.kt(i).b, d)
      );
      atten *= transmittance;

      // recursively shoot another shadow ray from the exit point
      glm::dvec3 exitPoint = shadowRay.at(i.getT()) + d * shadowRay.getDirection();
      atten *= shadowAttenuation(r, exitPoint);
    }
  }
  return atten;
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
  // returns the factor by which the light is attenuated due to shadows from POINT lights

  // setup
  ray shadowRay = getShadowRay(p, r); 
  isect i; 
  double light_distance = glm::length(this->position - p); // distance from point to light
  double max_t = light_distance / glm::length(shadowRay.getDirection());
  glm::dvec3 atten = glm::dvec3(1.0, 1.0, 1.0);

  // intersection loop: check for intersections
  if (scene->intersect(shadowRay, i)) {
    // if the intersection is farther than the light, then it doesn't affect shadow attenuation
    if (i.getT() > max_t) {
      return atten;
    }

    bool inside = r.type() == ray::REFRACTION;
    double d; 
    if (inside) {
      if (debugMode) {
        cout << "(shadowAttenuation) causal ray is already inside the object" << endl;
      }
      d = glm::length(shadowRay.at(i.getT()) - shadowRay.getPosition());
    } else {
      d = getDistanceInObject(scene, shadowRay, i, inside);
    }
    // calculate kt^d for transmissive objects
    if (debugMode) {
      cout << "(shadowAttenuation) Shadow Attenuation distance in object: " << d << endl;
      cout << "(shadowAttenuation) causal ray type: " << r.type() << endl;
      cout << "(shadowAttenuation) shadowRay start" << shadowRay.getPosition() << endl;
      cout << "(shadowAttenuation) intersection location: " << shadowRay.at(i.getT()) << endl;
      cout << "(shadowAttenuation) manual distance: " << glm::length(shadowRay.at(i.getT()) - shadowRay.getPosition()) << endl;
    }
    const Material& m = i.getMaterial();
    if (!m.Trans()) {
      return glm::dvec3(0.0, 0.0, 0.0); 
    }
    if (d > RAY_EPSILON) {
      glm::dvec3 transmittance = glm::dvec3(
          std::pow(m.kt(i).r, d),
          std::pow(m.kt(i).g, d),
          std::pow(m.kt(i).b, d)
      );
      atten *= transmittance;

      // recursively shoot another shadow ray from the exit point
      glm::dvec3 exitPoint = shadowRay.at(i.getT()) + d * shadowRay.getDirection();
      atten *= shadowAttenuation(r, exitPoint);
    }
  } else {
    if (debugMode) {
      cout << "(shadowAttenuation) no intersection for shadowRay" << endl;
    }
  }
  return atten;
}


#define VERBOSE 0

