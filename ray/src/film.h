#ifndef __FILM_H__
#define __FILM_H__

#include <glm/vec3.hpp>
#include <vector>

enum class ToneMappingMethod {
  Reinhard,
  ACES,
};

class Film {
public:
  Film();

  void setSize(int w, int h);
  int width() const { return buffer_width; }
  int height() const { return buffer_height; }

  void addSample(int i, int j, glm::dvec3 color);
  void develop(int i, int j);
  void developAll();

  glm::dvec3 getPixel(int i, int j) const;
  void setPixel(int i, int j, glm::dvec3 color);
  unsigned char *data() { return buffer.data(); }

  ToneMappingMethod toneMappingMethod = ToneMappingMethod::Reinhard;

private:
  int bufferIndex(int i, int j) const;
  glm::dvec3 toneMap(glm::dvec3 color);

  int buffer_width = 0;
  int buffer_height = 0;

  // Sums of raw radiance, no clamping
  std::vector<glm::dvec3> hdr_buffer;
  // Number of samples per pixel
  std::vector<int> sample_count;
  // Final pixel values, clamped to [0, 255]. Display cache.
  std::vector<unsigned char> buffer;
};

#endif // __FILM_H__
