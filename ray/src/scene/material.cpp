#include "material.h"

#include <cmath>

#include "../ui/TraceUI.h"
#include "light.h"
#include "ray.h"
extern TraceUI *traceUI;

#include "../fileio/images.h"
#include <glm/gtx/io.hpp>
#include "bsdf.h"
#include <memory>

using namespace std;
extern bool debugMode;

Material::~Material() {}

// Apply the phong model to this point on the surface of the object, returning
// the color of that point.
glm::dvec3 Material::shade(Scene *scene, const ray &r, const isect &i) const {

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
    specular = this->ks(i) * pow(max(0.0, glm::dot(R, V)), this->shininess(i)); // NOTE: shininess() eventually handles texture mapping

    radiance += pLight->getColor() * (diffuse + specular) * pLight->distanceAttenuation(P) * pLight->shadowAttenuation(r, P, i);
  }
  return radiance;
}

std::unique_ptr<BxDF> Material::createBxDF(isect& i) const {
  if (this->Trans()) {
    // Dielectrics are always partially reflective (Fresnel). If the scene
    // file omits `reflective`, default kr to white so a "transmissive-only"
    // material still behaves like real glass.
    glm::dvec3 kr = this->Refl() ? this->kr(i) : glm::dvec3(1.0);
    if (this->Rough()) {
      return std::make_unique<RoughDielectricBSDF>(
          kr, this->kt(i), this->index(i), this->roughness(i));
    }
    return std::make_unique<DielectricBSDF>(kr, this->kt(i), this->index(i));
  } else if (this->Refl()) {
    if (this->Rough()) {
      // Conductor uses kr as the F0 tint (per-channel reflectance at normal incidence).
      return std::make_unique<ConductorBRDF>(this->kr(i), this->roughness(i));
    }
    return std::make_unique<SpecularBRDF>(this->kr(i));
  }
  return std::make_unique<LambertianBRDF>(this->kd(i));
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
  // convert from parametric space ([0, 1] x [0, 1]) to bitmap coordinates and 
  // perform bilinear interpolation of values

  // Convert parametric (UV) coordinates to bitmap coordinates 
  int x = (int)(coord.x * width);
  int y = (int)(coord.y * height);
  double dx = coord.x * width - x;
  double dy = coord.y * height - y;

  // Clamp to valid range, setting up bilinear interpolation
  int x0 = clamp(x, 0, width - 1);
  int x1 = clamp(x + 1, 0, width - 1); 
  int y0 = clamp(y, 0, height - 1);
  int y1 = clamp(y + 1, 0, height - 1);

  // bilinear interpolation of 4 neighboring pixels 
  glm::dvec3 p00 = getPixelAt(x0, y0);
  glm::dvec3 p10 = getPixelAt(x1, y0);
  glm::dvec3 p01 = getPixelAt(x0, y1);
  glm::dvec3 p11 = getPixelAt(x1, y1);
  glm::dvec3 result = (1 - dx) * (1 - dy) * p00 + // convince yourself of weighting here
                      dx * (1 - dy) * p10 + 
                      (1 - dx) * dy * p01 + 
                      dx * dy * p11;
  return result;
}

glm::dvec3 TextureMap::getPixelAt(int x, int y) const {
  // returns the value stored in bitmap at the given coordinates 
  // NOTE: bitmap is 1D and stores values in range [0, 255], but we return a glm::dvec3 with values in range [0.0, 1.0]

  int index = (y * width + x) * 3; // 3 channels per pixel (RGB)
  if (index < 0 || index + 2 >= data.size()) {
    // should never happen if clamping is correct
    if (debugMode) {
      assert(false); 
    }
    return glm::dvec3(0, 0, 0); // return black
  }
  double r = this->data[index] / 255.0;
  double g = this->data[index + 1] / 255.0;
  double b = this->data[index + 2] / 255.0;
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
