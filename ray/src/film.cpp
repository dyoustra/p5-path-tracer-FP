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

  // For tone mapping, we can try a few different methods.
  // Right now, you can choose between Reinhard or ACES filmic tonemapping.
  // glm::dvec3 exposed = avg * exposure;
  glm::dvec3 mapped = toneMap(avg);
  glm::dvec3 encoded = pow(mapped, 1.0 / 2.2);
  byte = clamp(encoded * 255.0, 0.0, 255.0);
}

void Film::developAll() {

}

glm::dvec3 Film::toneMap(glm::dvec3 color) {
  if (toneMappingMethod == ToneMappingMethod::Reinhard) {
      // Reinhard with white point, preserves a chosen "L_white" mapping to 1.0
    return color / (1.0 + color);
  } else if (toneMappingMethod == ToneMappingMethod::ACES) {
    return color / (1.0 + color);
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
