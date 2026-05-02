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
#include <memory>
#include <vector>

class BxDF;

// Cached per-intersection shading state shared between the BSDF sample
// (next bounce) and the NEE direct-lighting evaluation. Holds the things
// that are expensive or duplicated to recompute: the BxDF (heap-allocated
// via Material::createBxDF) and the local shading frame.
struct ShadingContext {
  std::unique_ptr<BxDF> bxdf;
  glm::dvec3 N;        // shading normal (world)
  glm::dvec3 b1, b2;   // tangent/bitangent (world); { b1, b2, N } is orthonormal
  glm::dvec3 P;        // world-space hit point
  glm::dvec3 wo_world; // outgoing dir in world frame (= -ray.dir)
  glm::dvec3 wo_local; // wo expressed in the local shading frame
};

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
  glm::dvec3 traceOneSample(int i, int j, int pass);
  glm::dvec3 traceRay(ray &r, const glm::dvec3 &thresh, int depth,
                      int portalDepth, double &length);

  void getBuffer(unsigned char *&buf, int &w, int &h);
  double aspectRatio();

  void traceImage(int w, int h);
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

  struct PathOutputs {
    glm::dvec3 albedo   = glm::dvec3(0.0);
    glm::dvec3 normal   = glm::dvec3(0.0);
    glm::dvec3 position = glm::dvec3(0.0);
    bool hasAOV = false;
  };

  glm::dvec3 pathTracePixel(double x, double y, PathOutputs* aov_out = nullptr);
  glm::dvec3 pathTrace(ray r, int maxDepth, PathOutputs* aov_out = nullptr);
  glm::dvec3 sampleDirect(const isect& i, const ShadingContext& ctx) const;

  std::unique_ptr<Scene> scene;
  Film film;

  double thresh;
  int buffer_width, buffer_height;
  bool m_bBufferReady;

  int bufferSize;

  unsigned int threads;
  int block_size;
  int tiles_x;
  int tiles_y;
  int total_blocks;
  int passes;
  int total_work;
  bool progressive_display;
  std::vector<std::thread> threadPool;
  std::atomic<int> next_work;
  std::atomic<int> finished_threads;
  std::atomic<bool> stopTrace;
};

#endif // __RAYTRACER_H__
