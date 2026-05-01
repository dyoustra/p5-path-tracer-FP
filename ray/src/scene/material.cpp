#include "material.h"

#include <cmath>

#include "../ui/TraceUI.h"
#include "light.h"
#include "ray.h"
#include "../sampling.h"
#include "../constants.h"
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


/*****
 * PATH TRACING STUFF BELOW
 ****/

/** 
 * This function evaluates the BSDF for this material at i given directions wo and wi.
 * 
 * For now, f(i, wo, wi) = (dot(N, wi) > 0) ? kd(i) / π : 0. Lambertian reflects only when 
 * wi is on the same hemisphere as N
 * 
 * TODO: upgrade this to handle more complex materials, including specular and transmissive ones.
 * @param i the intersection at which to evaluate the BSDF
 * @param wo the outgoing direction (towards the camera)
 * @param wi the incoming direction (towards the surface)
 * @return the BSDF value for this configuration
*/
glm::dvec3 Material::f(const isect& i, const glm::dvec3& wo, const glm::dvec3& wi) const {
  if (glm::dot(i.getN(), wi) > 0) {
    return this->kd(i) / M_PI;
  } else {
    return glm::dvec3(0.0);
  }
}

/**
 * picks a direction to reflect in
 * 
 * NOTE: 
 * sample_f and pdf must agree: if sample_f picks wi with density p, then pdf(wo, wi) must return
 * exactly p.
 * @param i the intersection at which to sample
 * @param wo the outgoing direction (towards the camera)
 * @param u a 2D random variable in [0, 1] x [0, 1] to use for sampling
 * @return a BSDFSample containing the sampled incoming direction, the BSDF value for this configuration, and the pdf of the sampled direction
 */
BSDFSample Material::sample_and_f(const isect& i, const glm::dvec3& wo, const glm::dvec2& u) const {
    BSDFSample bs;
    // 1) sample local-frame direction (Z = up = surface normal)
    double pdf;
    glm::dvec3 wi_local = Sampling::sampleCosineHemisphereLocal(u, pdf);

    // 2) build an orthonormal frame around the world-space normal
    glm::dvec3 N = i.getN();
    glm::dvec3 b1, b2;
    Sampling::orthonormalBasis(N, b1, b2);

    // 3) transform local -> world: wi = wi_local.x * b1 + wi_local.y * b2 + wi_local.z * N
    bs.wi  = b1 * wi_local.x + b2 * wi_local.y + N * wi_local.z;
    bs.f   = kd(i) / RayConstants::PI;
    bs.pdf = pdf;                  // cos/π by construction
    bs.isSpecular = false;
    bs.eta = 1.0;

    // Invariant: sample_and_f, f, and pdf must agree on the same wi.
    assert(std::abs(this->pdf(i, wo, bs.wi) - bs.pdf) < 1e-9);
    assert(glm::length(this->f(i, wo, bs.wi) - bs.f) < 1e-9);

    return bs;
}

double Material::pdf(const isect& i, const glm::dvec3& wo, const glm::dvec3& wi) const {
  // Cosine-weighted hemisphere pdf is cos(theta)/π. Below the horizon: 0.
  double cosTheta = glm::dot(i.getN(), wi);
  if (cosTheta <= 0.0) return 0.0;
  return cosTheta / RayConstants::PI;
}