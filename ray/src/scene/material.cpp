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
    glm::dvec3 specular = glm::dvec3(0.0);
    specular = this->ks(i) * pow(max(0.0, glm::dot(R, V)), this->shininess(i));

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


  // TODO: work here, chat generated this
  // Convert parametric coordinates to bitmap coordinates
  int x = (int)(coord.x * width);
  int y = (int)(coord.y * height);

  // Clamp to valid range
  x = max(0, min(x, width - 1));
  y = max(0, min(y, height - 1));

  return getPixelAt(x, y);
}

glm::dvec3 TextureMap::getPixelAt(int x, int y) const {
  // TODO: YOUR CODE HERE
  //
  // In order to add texture mapping support to the
  // raytracer, you need to implement this function.
  
  // This function should return the value stored in the bitmap at the given coordinates. Note that the bitmap is
  // stored as a one-dimensional array, so you will need to convert from 2D coordinates to a 1D index. Also, the bitmap stores color values as unsigned chars in the range [0, 255], but you
  // should return a glm::dvec3 with color values in the range [0.0, 1.0].
  int index = (y * width + x) * 3; // 3 channels per pixel (RGB)
  if (index < 0 || index + 2 >= data.size()) {
    // Out of bounds, return black or some default color
    return glm::dvec3(0, 0, 0);
  }
  double r = data[index] / 255.0;
  double g = data[index + 1] / 255.0;
  double b = data[index + 2] / 255.0;
  return glm::dvec3(r, g, b);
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
