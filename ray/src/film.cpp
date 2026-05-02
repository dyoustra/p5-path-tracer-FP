#include "film.h"

#include "fileio/pngimage.h"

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
  albedo_buffer.assign(pixelCount, glm::dvec3(0.0));
  normal_buffer.assign(pixelCount, glm::dvec3(0.0));
  position_buffer.assign(pixelCount, glm::dvec3(0.0));
  denoised_buffer.assign(pixelCount, glm::dvec3(0.0));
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
  int idx = bufferIndex(i, j);
  glm::dvec3 avg;
  if (useDenoiseBuffer) {
    avg = denoised_buffer[idx];                              // already averaged
  } else {
    int n = sample_count[idx];
    avg = (n > 0) ? (hdr_buffer[idx] / (double) n) : glm::dvec3(0.0);
  }

  glm::dvec3 exposed = avg * this->exposure;
  glm::dvec3 mapped = toneMap(exposed);
  // Gamma correction -> sRGB
  glm::dvec3 encoded = pow(mapped, glm::dvec3(1.0 / 2.2));
  // Scale to [0, 255] and clamp anything that still lies outside after tone mapping.
  glm::dvec3 byte = clamp(encoded * 255.0, 0.0, 255.0);
  // must do * 3 bc buffer is a 1D array of bytes with 3 (R, G, B) bytes per pixel.
  buffer[idx * 3]     = (unsigned char) byte.r;
  buffer[idx * 3 + 1] = (unsigned char) byte.g;
  buffer[idx * 3 + 2] = (unsigned char) byte.b;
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


// DENOISE FUNCTIONS

void Film::addAOV(int i, int j, const glm::dvec3& albedo, const glm::dvec3& normal, const glm::dvec3& position) {
  int idx = bufferIndex(i, j);
  // Accumulate so per-sample contributions can be averaged later via sample_count.
  albedo_buffer[idx]   += albedo;
  normal_buffer[idx]   += normal;
  position_buffer[idx] += position;
}

// Joint bilateral denoiser
// Smooths the averaged HDR radiance using albedo + normal + position AOVs as edge guides
//
// radius   - half-window size; total window is (2r+1)^2
// sigma_s  - Gaussian sigma for pixel distance (try ~radius/2)
// sigma_a  - Gaussian sigma for albedo difference (try ~0.1)
// sigma_n  - Gaussian sigma for normal "distance" 1 - dot(N, N') (try ~0.2)
// sigma_p  - Gaussian sigma for world-space position difference (try ~0.1 for a 2x2x2 scene)
void Film::denoise(int radius, double sigma_s, double sigma_a, double sigma_n, double sigma_p) {
  const size_t pixelCount = (size_t) buffer_width * (size_t) buffer_height;

  // Pre-compute averaged AOVs and radiance per pixel. Saves redundant
  // divides inside the O(W*H*window^2) inner loop.
  std::vector<glm::dvec3> avgL(pixelCount, glm::dvec3(0.0));
  std::vector<glm::dvec3> avgA(pixelCount, glm::dvec3(0.0));
  std::vector<glm::dvec3> avgN(pixelCount, glm::dvec3(0.0, 0.0, 1.0));
  std::vector<glm::dvec3> avgP(pixelCount, glm::dvec3(0.0));
  std::vector<unsigned char> valid(pixelCount, 0);

  for (int j = 0; j < buffer_height; j++) {
    for (int i = 0; i < buffer_width; i++) {
      int idx = bufferIndex(i, j);
      int n = sample_count[idx];
      if (n == 0) continue;
      double inv_n = 1.0 / double(n);
      avgL[idx] = hdr_buffer[idx]      * inv_n;
      avgA[idx] = albedo_buffer[idx]   * inv_n;
      avgP[idx] = position_buffer[idx] * inv_n;
      glm::dvec3 nSum = normal_buffer[idx] * inv_n;
      double len = glm::length(nSum);
      if (len > 1e-9) avgN[idx] = nSum / len;
      valid[idx] = 1;
    }
  }

  // Pre-compute the constant denominators in the Gaussians.
  const double inv2_ss = 1.0 / (2.0 * sigma_s * sigma_s);
  const double inv2_aa = 1.0 / (2.0 * sigma_a * sigma_a);
  const double inv2_nn = 1.0 / (2.0 * sigma_n * sigma_n);
  const double inv2_pp = 1.0 / (2.0 * sigma_p * sigma_p);

  for (int j = 0; j < buffer_height; j++) {
    for (int i = 0; i < buffer_width; i++) {
      int idx_c = bufferIndex(i, j);
      if (!valid[idx_c]) {
        denoised_buffer[idx_c] = glm::dvec3(0.0);
        continue;
      }
      const glm::dvec3& L_c = avgL[idx_c];
      const glm::dvec3& A_c = avgA[idx_c];
      const glm::dvec3& N_c = avgN[idx_c];
      const glm::dvec3& P_c = avgP[idx_c];

      glm::dvec3 accum(0.0);
      double wsum = 0.0;

      for (int dy = -radius; dy <= radius; dy++) {
        int nj = j + dy;
        if (nj < 0 || nj >= buffer_height) continue;
        for (int dx = -radius; dx <= radius; dx++) {
          int ni = i + dx;
          if (ni < 0 || ni >= buffer_width) continue;
          int idx_n = bufferIndex(ni, nj);
          if (!valid[idx_n]) continue;

          // Spatial Gaussian on pixel distance
          double r2 = double(dx * dx + dy * dy);
          double w_s = std::exp(-r2 * inv2_ss);

          // Albedo similarity (squared euclidean distance in dvec3)
          glm::dvec3 dA = avgA[idx_n] - A_c;
          double w_a = std::exp(-glm::dot(dA, dA) * inv2_aa);

          // Normal similarity: distance metric is (1 - cos(theta)) squared
          double cosNN = glm::clamp(glm::dot(avgN[idx_n], N_c), -1.0, 1.0);
          double dN    = 1.0 - cosNN;
          double w_n   = std::exp(-(dN * dN) * inv2_nn);

          // Position similarity (world-space squared distance) — keeps box-front
          // pixels from blurring with coplanar wall pixels behind them.
          glm::dvec3 dP = avgP[idx_n] - P_c;
          double w_p = std::exp(-glm::dot(dP, dP) * inv2_pp);

          double w = w_s * w_a * w_n * w_p;
          accum += w * avgL[idx_n];
          wsum  += w;
        }
      }

      denoised_buffer[idx_c] = (wsum > 0.0) ? (accum / wsum) : L_c;
    }
  }

  useDenoiseBuffer = true;
}

// Write the averaged albedo and normal AOVs to two PNGs for visual inspection.
// Albedo: clamp to [0,1], gamma-encode (1/2.2), * 255.
// Normal: normalize, remap [-1,1] -> [0,1], * 255 (no gamma; geometric data).
void Film::dumpAOVs(const std::string& albedo_path, const std::string& normal_path) {
  const size_t pixelCount = (size_t) buffer_width * (size_t) buffer_height;
  std::vector<unsigned char> albedoBytes(pixelCount * 3, 0);
  std::vector<unsigned char> normalBytes(pixelCount * 3, 0);

  for (int j = 0; j < buffer_height; j++) {
    for (int i = 0; i < buffer_width; i++) {
      int idx = bufferIndex(i, j);
      int n = sample_count[idx];

      glm::dvec3 albedo(0.0);
      glm::dvec3 normal(0.0, 0.0, 1.0);   // default for unsampled / missed pixels

      if (n > 0) {
        albedo = albedo_buffer[idx] / (double) n;
        glm::dvec3 normSum = normal_buffer[idx] / (double) n;
        double len = glm::length(normSum);
        if (len > 1e-9) normal = normSum / len;
      }

      // Encode albedo: clamp -> gamma -> 8-bit
      glm::dvec3 a = glm::clamp(albedo, 0.0, 1.0);
      a = glm::pow(a, glm::dvec3(1.0 / 2.2));
      a = glm::clamp(a * 255.0, 0.0, 255.0);
      albedoBytes[idx * 3 + 0] = (unsigned char) a.r;
      albedoBytes[idx * 3 + 1] = (unsigned char) a.g;
      albedoBytes[idx * 3 + 2] = (unsigned char) a.b;

      // Encode normal: -1..1 -> 0..1 -> 8-bit (no gamma)
      glm::dvec3 ne = glm::clamp(normal * 0.5 + 0.5, 0.0, 1.0) * 255.0;
      normalBytes[idx * 3 + 0] = (unsigned char) ne.r;
      normalBytes[idx * 3 + 1] = (unsigned char) ne.g;
      normalBytes[idx * 3 + 2] = (unsigned char) ne.b;
    }
  }

  writePNG(albedo_path.c_str(), buffer_width, buffer_height, albedoBytes.data());
  writePNG(normal_path.c_str(), buffer_width, buffer_height, normalBytes.data());
}

