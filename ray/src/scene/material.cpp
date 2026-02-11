#include "material.h"

#include <cmath>

#include "../ui/TraceUI.h"
#include "light.h"
#include "ray.h"
extern TraceUI *traceUI;

#include "../fileio/images.h"
#include <glm/gtx/io.hpp>
#include <iostream>

using namespace std;
extern bool debugMode;

Material::~Material() {}

// Apply the phong model to this point on the surface of the object, returning
// the color of that point.
glm::dvec3 Material::shade(Scene *scene, const ray &r, const isect &i) const {
  // TODO: YOUR CODE HERE
  // TODO: deal with material bools?

  // For now, this method just returns the diffuse color of the object.
  // This gives a single matte color for every distinct surface in the
  // scene, and that's it.  Simple, but enough to get you started.
  // (It's also inconsistent with the phong model...)

  // Your mission is to fill in this method with the rest of the phong
  // shading model, including the contributions of all the light sources.
  // You will need to call both distanceAttenuation() and
  // shadowAttenuation()
  // somewhere in your code in order to compute shadows and light falloff.
  if (debugMode) {
    std::cout << "Debugging Phong code..." << std::endl;
  }

  glm::dvec3 radiance = glm::dvec3(0, 0, 0);

  // emissive
  radiance += this->ke(i);
  
  // ambient (constant for the scene) 
  radiance += scene->ambient() * this->ka(i);

  // intersection point
  glm::dvec3 P = r.at(i.getT()); 

  for ( const auto& pLight : scene->getAllLights() ) {
    // pLight has type Light*
    glm::dvec3 L = -pLight->getDirection(P); // light direction (light to point)
    glm::dvec3 R = glm::reflect(L, i.getN()); // reflection direction (around normal)
    glm::dvec3 V = -glm::normalize(r.getDirection()); // view direction
  
    glm::dvec3 diffuse = this->kd(i) * std::fabs(glm::dot(i.getN(), L)); // note, getN(0) normalizes. We abs value the diffuse component. if having issues, try clamping.

    // NOTE: max(0) vs abs is possible here; design choice)
    // // Only compute specular for primary (VISIBILITY) rays - reflected rays shouldn't show specular highlights
    // Reference solution computes specular for all rays. as such, we do not check ray type to match reference solution.
    glm::dvec3 specular = glm::dvec3(0.0);
    // if (r.type() == ray::VISIBILITY) {
      specular = this->ks(i) * pow(max(0.0, glm::dot(R, V)), this->shininess(i));
    // }

    radiance += pLight->getColor() * (diffuse + specular) * pLight->distanceAttenuation(P) * pLight->shadowAttenuation(r, P, i);
  }
  return radiance;
}

TextureMap::TextureMap(string filename) {
  data = readImage(filename.c_str(), width, height);
  if (data.empty()) {
    width = 0;
    height = 0;
    string error("Unable to load texture map '");
    error.append(filename);
    error.append("'.");
    throw TextureMapException(error);
  }
}

glm::dvec3 TextureMap::getMappedValue(const glm::dvec2 &coord) const {
  // TODO: YOUR CODE HERE
  //
  // In order to add texture mapping support to the
  // raytracer, you need to implement this function.
  // What this function should do is convert from
  // parametric space which is the unit square
  // [0, 1] x [0, 1] in 2-space to bitmap coordinates,
  // and use these to perform bilinear interpolation
  // of the values.

  return glm::dvec3(1, 1, 1);
}

glm::dvec3 TextureMap::getPixelAt(int x, int y) const {
  // TODO: YOUR CODE HERE
  //
  // In order to add texture mapping support to the
  // raytracer, you need to implement this function.

  return glm::dvec3(1, 1, 1);
}

glm::dvec3 MaterialParameter::value(const isect &is) const {
  if (0 != _textureMap)
    return _textureMap->getMappedValue(is.getUVCoordinates());
  else
    return _value;
}

double MaterialParameter::intensityValue(const isect &is) const {
  if (0 != _textureMap) {
    glm::dvec3 value(_textureMap->getMappedValue(is.getUVCoordinates()));
    return (0.299 * value[0]) + (0.587 * value[1]) + (0.114 * value[2]);
  } else
    return (0.299 * _value[0]) + (0.587 * _value[1]) + (0.114 * _value[2]);
}
