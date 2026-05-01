#ifndef __RAYTRACER_H__
#define __RAYTRACER_H__

#define MAX_THREADS 32

// The main ray tracer.

#include "film.h"
#include "scene/cubeMap.h"
#include "scene/ray.h"
#include <glm/vec3.hpp>
#include <thread>
#include <time.h>
#include <atomic>
#include <vector>

class Scene;
class Pixel {
public:
  Pixel(int i, int j, unsigned char *ptr) : ix(i), jy(j), value(ptr) {}

  int ix;
  int jy;
  unsigned char *value;
};


class RayTracer {
public:
  RayTracer();
  ~RayTracer();

  glm::dvec3 tracePixel(int i, int j);
  glm::dvec3 traceRay(ray &r, const glm::dvec3 &thresh, int depth,
                      int portalDepth, double &length);

  void getBuffer(unsigned char *&buf, int &w, int &h);
  double aspectRatio();

  void traceImage(int w, int h);
  int aaImage();
  bool checkRender();
  void waitRender();
  void stopTracing();

  void traceSetup(int w, int h);

  bool loadScene(const char *fn);
  bool sceneLoaded() { return scene != 0; }

  void setReady(bool ready) { m_bBufferReady = ready; }
  bool isReady() const { return m_bBufferReady; }

  const Scene &getScene() { return *scene; }

private:
  glm::dvec3 trace(double x, double y);
  void workerLoop();

  glm::dvec3 pathTrace(ray r, int maxDepth);
  glm::dvec3 sampleDirect(const ray& r, const isect& i) const;

  std::unique_ptr<Scene> scene;
  Film film;

  double thresh;
  int buffer_width, buffer_height;
  bool m_bBufferReady;

  int bufferSize;
  double aaThresh;
  int samples;

  unsigned int threads;
  int block_size;
  int tiles_x;
  int tiles_y;
  int total_blocks;
  std::vector<std::thread> threadPool;
  std::atomic<int> next_block;
  std::atomic<int> finished_threads;
  std::atomic<bool> stopTrace;
};

#endif // __RAYTRACER_H__
