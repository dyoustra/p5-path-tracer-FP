#include "film.h"

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>

Film::Film() {}

void Film::setSize(int w, int h) {
  buffer_width = w;
  buffer_height = h;
  size_t pixelCount = (size_t)w * (size_t)h;
  hdr_buffer.assign(pixelCount, glm::dvec3(0.0));
  sample_count.assign(pixelCount, 0);
  buffer.assign(pixelCount * 3, 0);
}

int Film::bufferIndex(int i, int j) const {
  return i + j * buffer_width;
}

void Film::addSample(int i, int j, glm::dvec3 color) {
  this->hdr_buffer[bufferIndex(i, j)] += color;
  this->sample_count[bufferIndex(i, j)]++;
}

void Film::develop(int i, int j) {
  // We can try a few different image reconstruction methods here.
  // Right now, we're only doing a box filter, but check pbr chapter 8.8 for others.
  glm::dvec3 avg = hdr_buffer[bufferIndex(i, j)] / (double) sample_count[bufferIndex(i, j)];

  glm::dvec3 exposed = avg * this->exposure;
  glm::dvec3 mapped = toneMap(exposed);
  // Gamma correction -> sRGB
  glm::dvec3 encoded = pow(mapped, glm::dvec3(1.0 / 2.2));
  // Scale to [0, 255] and clamp anything that still lies outside after tone mapping.
  glm::dvec3 byte = clamp(encoded * 255.0, 0.0, 255.0);
  // must do * 3 bc buffer is a 1D array of bytes with 3 (R, G, B) bytes per pixel.
  buffer[bufferIndex(i, j) * 3] = (unsigned char) byte.r;
  buffer[bufferIndex(i, j) * 3 + 1] = (unsigned char) byte.g;
  buffer[bufferIndex(i, j) * 3 + 2] = (unsigned char) byte.b;
}

// Develop all pixels in the film.
// Called after traceImage is done.
void Film::developAll() {
  for (int i = 0; i < buffer_width; i++) {
    for (int j = 0; j < buffer_height; j++) {
      develop(i, j);
    }
  }
}

// Squashes HDR values to a mostly bounded display range.
// We have a few different tone mapping methods to choose from.
glm::dvec3 Film::toneMap(glm::dvec3 color) {
  if (toneMappingMethod == ToneMappingMethod::Reinhard) {
      // Reinhard with white point, preserves a chosen "L_white" mapping to 1.0
    return reinhard_white(color);
  } else if (toneMappingMethod == ToneMappingMethod::ACES) {
    return aces(color);
  }
  return color;
}

glm::dvec3 Film::getPixel(int i, int j) const {
  const unsigned char *pixel = buffer.data() + (i + j * buffer_width) * 3;
  return glm::dvec3((double)pixel[0] / 255.0, (double)pixel[1] / 255.0,
                    (double)pixel[2] / 255.0);
}

void Film::setPixel(int i, int j, glm::dvec3 color) {
  unsigned char *pixel = buffer.data() + (i + j * buffer_width) * 3;

  pixel[0] = (int)(255.0 * color[0]);
  pixel[1] = (int)(255.0 * color[1]);
  pixel[2] = (int)(255.0 * color[2]);
}

// MARK: Tone Mapping
// Lw is the white point, default is 4.0 from film.h
glm::dvec3 Film::reinhard_white(glm::dvec3 c, double Lw) {          
  return c * (1.0 + c / (Lw*Lw)) / (1.0 + c);
}

// ACES filmic tonemapping

glm::dvec3 Film::aces(glm::dvec3 c) {                                     
  constexpr double a = 2.51, b = 0.03, c0 = 2.43, d = 0.59, e = 0.14;
  return glm::clamp((c * (a*c + b)) / (c * (c0*c + d) + e), 0.0, 1.0);                                                                                                                                                               
}