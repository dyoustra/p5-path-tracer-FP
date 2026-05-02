// The main ray tracer.

#include <stdlib.h>
#pragma warning(disable : 4786)

#include "RayTracer.h"
#include "scene/light.h"
#include "scene/material.h"
#include "scene/ray.h"
#include "SceneObjects/portal.h"
#include "scene/bsdf.h"
#include "sampling.h"

#include "parser/JsonParser.h"
#include "parser/Parser.h"
#include "parser/Tokenizer.h"
#include <json.hpp>

#include "ui/TraceUI.h"
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtx/io.hpp>
#include <string.h> // for memset
#include <thread>
#include <atomic>
#include <vector>

#include <fstream>
#include <iostream>
#include <memory>

using namespace std;
extern TraceUI *traceUI;
bool debugMode = false;

inline double maxComp(const glm::dvec3& v) { return std::max({v.r, v.g, v.b}); }

// Trace a top-level ray through pixel(i,j), i.e. normalized window coordinates
// (x,y), through the projection plane, and out into the scene. All we do is
// enter the main ray-tracing method, getting things started by plugging in an
// initial ray weight of (0.0,0.0,0.0) and an initial recursion depth of 0.
// * COMPLETE
glm::dvec3 RayTracer::trace(double x, double y) {
  // Clear out the ray cache in the scene for debugging purposes,
  if (TraceUI::m_debug) {
    scene->clearIntersectCache();
  }

  // Creates a ray through the camera at the given pixel
  ray r(glm::dvec3(0, 0, 0), glm::dvec3(0, 0, 0), glm::dvec3(1, 1, 1), ray::VISIBILITY);
  scene->getCamera().rayThrough(x, y, r);

  double dummy;
  double threshValue = traceUI->getThreshold();
  glm::dvec3 threshold = glm::dvec3(threshValue, threshValue, threshValue);
  return traceRay(r, threshold, traceUI->getDepth(), traceUI->getPortalDepth(), dummy);
}

// Builds a camera ray for normalized pixel (x,y) and runs the iterative path
// tracer. Lives here so tracePixel can call it directly when path tracing,
// without going through trace() and rechecking the mode.
glm::dvec3 RayTracer::pathTracePixel(double x, double y, PathOutputs* aov_out) {
  if (TraceUI::m_debug) {
    scene->clearIntersectCache();
  }
  ray r(glm::dvec3(0, 0, 0), glm::dvec3(0, 0, 0), glm::dvec3(1, 1, 1), ray::VISIBILITY);
  scene->getCamera().rayThrough(x, y, r);
  return pathTrace(r, traceUI->getDepth(), aov_out);
}

// One-shot trace at pixel (i, j) used by the debug-click path in TraceGLWindow.
// Traces the full SPP up front by delegating to traceOneSample in a loop, then
// returns the running mean for callers that want a return value.
glm::dvec3 RayTracer::tracePixel(int i, int j) {
  if (!sceneLoaded())
    return glm::dvec3(0.0);

  int n_passes = traceUI->pathTrace() ? traceUI->getSamplesPerPixel() : 1;
  glm::dvec3 acc(0.0);
  for (int p = 0; p < n_passes; p++) {
    acc += traceOneSample(i, j, p);
  }
  return acc / double(n_passes);
}

// Adds one sample to pixel (i, j) at progressive pass index `pass`. Reads
// hdr_buffer + sample_count grow incrementally so callers (workerLoop) can
// call film.develop() between passes for live, refining display.
glm::dvec3 RayTracer::traceOneSample(int i, int j, int pass) {
  // Whitted: one sample, pixel center, no jitter.
  if (!traceUI->pathTrace()) {
    double x = double(i) / double(buffer_width);
    double y = double(j) / double(buffer_height);
    glm::dvec3 c = trace(x, y);
    film.addSample(i, j, c);
    return c;
  }

  int spp = traceUI->getSamplesPerPixel();
  int k = (int)std::ceil(std::sqrt((double)spp));
  int sx = pass % k;
  int sy = (pass / k) % k;
  double jx = (sx + Sampling::rand1()) / double(k);
  double jy = (sy + Sampling::rand1()) / double(k);
  double x = (i + jx) / double(buffer_width);
  double y = (j + jy) / double(buffer_height);
  PathOutputs aov;
  glm::dvec3 c = pathTracePixel(x, y, &aov);
  c = glm::min(c, glm::dvec3(traceUI->getFireflyClamp())); // simple clamping to avoid extreme outliers dominating the image
  film.addSample(i, j, c);
  film.addAOV(i, j, aov.albedo, aov.normal, aov.position); // for now, we always call addAOV, but we can add a counter later to be more precise to divide by that instead of sample_count later on
  return c;
}

glm::dvec3 RayTracer::traceRay(ray &r, const glm::dvec3 &thresh, int depth, int portalDepth, double &t) {
  if (depth < 0) {
    return glm::dvec3(0.0, 0.0, 0.0);
  }

  #if VERBOSE 
    cout << "== depth: " << depth << " tracing ray: " << r << endl;
  #endif

  // Adaptive Termination Optimization
  glm::dvec3 atten = r.getAtten();
  double maxAtten = std::max(atten.r, std::max(atten.g, atten.b));
  if (r.type() != ray::VISIBILITY && maxAtten < thresh.r) {
    if (debugMode) {
      assert(thresh.r == thresh.g && thresh.g == thresh.b);
    }
    return r.getAtten();
  }

  // handle closest ray-object intersection
  isect rayIsect;
  glm::dvec3 colorC(0.0, 0.0, 0.0);  
  if (scene->intersect(r, rayIsect)) {
    const Material &m = rayIsect.getMaterial();
    // portal intersection — skip shading, just pass through
    const Portal* portal = (portalDepth > 0) ? dynamic_cast<const Portal*>(rayIsect.getObject()) : nullptr;
    if (portal && portal->getTarget()) {
      ray transferRay = portal->transferRay(r, rayIsect);
      double dummy;
      colorC = traceRay(transferRay, thresh, depth, portalDepth - 1, dummy);
    } else {
      // phong shading (see equations.pdf)
      colorC = m.shade(scene.get(), r, rayIsect);
      r.setAtten(colorC);
    }

    // refraction
    bool hasTIR = false;
    if (m.Trans()) {
      ray refraction = r.refract(rayIsect); // returns ray::REFLECTION when TIR occurs
      hasTIR = (refraction.type() == ray::REFLECTION); 
      double dummy;
      glm::dvec3 I_transmit = traceRay(refraction, thresh, depth - 1, portalDepth, dummy);
      colorC += I_transmit;
    }
    r.setAtten(colorC); 

    // reflection (avoid TIR double counting)
    if (m.Refl() && !hasTIR) {
      double dummy;
      ray reflection = r.reflect(rayIsect);
      glm::dvec3 I_reflect = traceRay(reflection, thresh, depth - 1, portalDepth, dummy);
      colorC += m.kr(rayIsect) * I_reflect;
    }

    // Beer's law attenuation (kt^d) when exiting the material
    if (r.type() == ray::REFRACTION || r.type() == ray::REFLECTION) {
      bool insideObject = glm::dot(r.getDirection(), rayIsect.getN()) > 0;
      glm::dvec3 transmittance = glm::dvec3(1.0, 1.0, 1.0);
      double d = glm::length(r.at(rayIsect.getT()) - r.getPosition());
      if (insideObject && m.Trans()) {
        transmittance = glm::dvec3(
            std::pow(m.kt(rayIsect).r, d),
            std::pow(m.kt(rayIsect).g, d),
            std::pow(m.kt(rayIsect).b, d)
        );
        colorC *= transmittance;
        if (m.Emis()) {
        /* 
            --- Radioactive Goop Math (Derived from Radiative Transfer Equation) ---
            Let D = distance traveled through the object.
            Let Transmittance (T) = pow(_kt, D) 

            Integrated Volumetric Equation for Whitted Tracer:
            L_total = (L_background * T) + (_ke * D)

            Logic: 
            1. Background light (L_background) is dimmed by Transmittance (T).
            2. Emissive light (_ke) is integrated (added) along the path length (D).
          */
          colorC += m.ke(rayIsect) * d;
        }
      }
    }
  } else {
    colorC = traceUI->cubeMap() ? traceUI->getCubeMap()->getColor(r) : glm::dvec3(0.0, 0.0, 0.0);
  }
  r.setAtten(colorC);

  #if VERBOSE
    std::cerr << "== depth: " << depth + 1 << " done, returning: " << colorC
              << std::endl;
  #endif
  
  return colorC;
}

RayTracer::RayTracer()
    : scene(nullptr), thresh(0), buffer_width(0), buffer_height(0),
      m_bBufferReady(false) {
}

RayTracer::~RayTracer() {}

void RayTracer::getBuffer(unsigned char *&buf, int &w, int &h) {
  buf = film.data();
  w = buffer_width;
  h = buffer_height;
}

double RayTracer::aspectRatio() {
  return sceneLoaded() ? scene->getCamera().getAspectRatio() : 1;
}

bool RayTracer::loadScene(const char *fn) {
  ifstream ifs(fn);
  if (!ifs) {
    string msg("Error: couldn't read scene file ");
    msg.append(fn);
    traceUI->alert(msg);
    return false;
  }

  // Check if fn ends in '.ray'
  bool isRay = false;
  const char *ext = strrchr(fn, '.');
  if (ext && !strcmp(ext, ".ray"))
    isRay = true;

  // Strip off filename, leaving only the path:
  string path(fn);
  if (path.find_last_of("\\/") == string::npos)
    path = ".";
  else
    path = path.substr(0, path.find_last_of("\\/"));

  if (isRay) {
    // .ray Parsing Path
    // Call this with 'true' for debug output from the tokenizer
    Tokenizer tokenizer(ifs, false);
    Parser parser(tokenizer, path);
    try {
      scene.reset(parser.parseScene());
    } catch (SyntaxErrorException &pe) {
      traceUI->alert(pe.formattedMessage());
      return false;
    } catch (ParserException &pe) {
      string msg("Parser: fatal exception ");
      msg.append(pe.message());
      traceUI->alert(msg);
      return false;
    } catch (TextureMapException e) {
      string msg("Texture mapping exception: ");
      msg.append(e.message());
      traceUI->alert(msg);
      return false;
    }
  } else {
    // JSON Parsing Path
    try {
      JsonParser parser(path, ifs);
      scene.reset(parser.parseScene());
    } catch (ParserException &pe) {
      string msg("Parser: fatal exception ");
      msg.append(pe.message());
      traceUI->alert(msg);
      return false;
    } catch (const json::exception &je) {
      string msg("Invalid JSON encountered ");
      msg.append(je.what());
      traceUI->alert(msg);
      return false;
    }
  }

  if (!sceneLoaded())
    return false;

  scene->buildAreaLights();
  return true;
}


// Initializes local RT.h variables. If we add more, we can set them up here.
void RayTracer::traceSetup(int w, int h) {
  buffer_width = w;
  buffer_height = h;
  bufferSize = w * h * 3;
  film.setSize(w, h);
  m_bBufferReady = true;

  /*
   * Sync with TraceUI
   */

  threads = traceUI->getThreads();
  block_size = traceUI->getBlockSize();
  thresh = traceUI->getThreshold();

  if (traceUI->bvhSwitch()) {
    scene->buildBVH();
  }

  next_work = 0;
  finished_threads = 0;
  stopTrace.store(false);
  tiles_x = (w + block_size - 1) / block_size;
  tiles_y = (h + block_size - 1) / block_size;
  total_blocks = tiles_x * tiles_y;
  passes = traceUI->pathTrace() ? traceUI->getSamplesPerPixel() : 1;
  total_work = total_blocks * passes;
  // Headless CLI never reads the byte buffer until waitRender() runs
  // developAll() at the end, so skip per-pass tonemap there.
  progressive_display = traceUI->isInteractive();
  
  for (auto &t : threadPool) {
    if (t.joinable()) t.join();
  }
  threadPool.clear();
  threadPool.reserve(threads);
}

/*
 * RayTracer::traceImage
 *	Trace the image and store the pixel data in RayTracer::buffer.
 *	Arguments:
 *		w:	width of the image buffer
 *		h:	height of the image buffer
 */
void RayTracer::traceImage(int w, int h) {
  // Always call traceSetup before rendering anything.
  traceSetup(w, h);
  for (int i = 0; i < threads; i++) {
    threadPool.push_back(std::thread(&RayTracer::workerLoop, this));
  }
}

// Checks if the rendering process is done.
bool RayTracer::checkRender() {
  return finished_threads.load() == threads;
}

// Waits for the rendering process to finish.
void RayTracer::waitRender() {
  for (auto &thread : threadPool) {
    thread.join();
  }
  if (traceUI->getDenoise()) {
    film.denoise(traceUI->getDenoiseRadius(),
                 traceUI->getDenoiseSigmaSpatial(),
                 traceUI->getDenoiseSigmaAlbedo(),
                 traceUI->getDenoiseSigmaNormal(),
                 traceUI->getDenoiseSigmaPosition());
  }
  film.developAll();
  // only used to debug: film.dumpAOVs("debug_albedo.png", "debug_normal.png");
}

// Progressive worker: one (block, pass) work item per fetch. Because the
// counter increments linearly, threads collectively walk pass 0 across all
// blocks before any thread starts pass 1 -- so the GUI's poll-driven refresh
// shows the whole image at 1 spp, then 2 spp, etc., with no barrier needed.
void RayTracer::workerLoop() {
  while (!stopTrace.load()) {
    int work_index = next_work.fetch_add(1);
    if (work_index >= total_work) break;
    int pass = work_index / total_blocks;
    int block_index = work_index % total_blocks;

    int start_x = (block_index % tiles_x) * block_size;
    int start_y = (block_index / tiles_x) * block_size;
    int end_x = min(start_x + block_size, buffer_width);
    int end_y = min(start_y + block_size, buffer_height);
    for (int i = start_x; i < end_x; i++) {
      for (int j = start_y; j < end_y; j++) {
        traceOneSample(i, j, pass);
        if (progressive_display) film.develop(i, j);
      }
    }
  }
  finished_threads.fetch_add(1);
}

void RayTracer::stopTracing() {
  stopTrace.store(true);
}


/*** PATH TRACING BELOW ***/

glm::dvec3 RayTracer::pathTrace(ray r, int maxDepth, PathOutputs* aov_out) {
  glm::dvec3 L(0.0);
  glm::dvec3 beta(1.0);
  bool specularBounce = false;   // no previous ray was specular at start of path
  double pdf_b = 0.0;     // BSDF pdf from previous bounce
  glm::dvec3 prev_P(0.0); // previous shading point (for light pdf computation) 

  for (int bounces = 0; ; bounces++) {
    isect i;
    bool hit = scene->intersect(r, i);

    // miss -> environment
    if (!hit) {
      if (traceUI->cubeMap()) {
        L += beta * traceUI->getCubeMap()->getColor(r);
      }
      break;
    }

    const Material& m = i.getMaterial();
    glm::dvec3 N        = i.getN();
    glm::dvec3 P        = r.at(i);
    glm::dvec3 wo_world = -r.getDirection();

    if (bounces == 0 && aov_out) {
      aov_out->albedo = m.kd(i);  // proxy: diffuse reflectance for Lambertian
                                  // this is reasonable for non-diffuse materials too. For mirrors, kd(i) ~ 0, so it
                                  // doesnt contribute much. For glass, similar story.
      aov_out->normal   = N;
      aov_out->position = P;      // 3rd guide for joint bilateral: distinguishes coplanar surfaces at different depths
      aov_out->hasAOV   = true;
    }

    glm::dvec3 Le = m.ke(i);
    if (maxComp(Le) > 0.0) {
      if (bounces == 0 || specularBounce) {
        // primary or specular bounce: NEE could not have sampled this hit
        L += beta * Le;
      } else {
        const SceneObject* obj = dynamic_cast<const SceneObject*>(i.getObject());
        const Light* hitLight = obj ? scene->findAreaLightForObject(obj) : nullptr;
        if (hitLight) {
          // MIS weight: BSDF strategy vs NEE strategy for this hit
          double light_pmf = 1.0 / double(scene->getAllLights().size());
          double light_pdf = hitLight->pdfLi(prev_P, r.getDirection());
          double full_light_pdf = light_pmf * light_pdf;
          double w_b = (pdf_b * pdf_b) / (pdf_b * pdf_b + full_light_pdf * full_light_pdf);
          L += beta * Le * w_b;
        } else {
          // emissive non-samplable geometry: full weight
          L += beta * Le;
        }
      }
    }

    // Build the BxDF and shading frame ONCE for this hit. Both NEE
    // (sampleDirect) and the BSDF sample below consume them.
    ShadingContext ctx;
    ctx.N        = i.getN();
    ctx.P        = r.at(i);
    ctx.wo_world = -r.getDirection();
    Sampling::orthonormalBasis(ctx.N, ctx.b1, ctx.b2);
    ctx.wo_local = glm::dvec3(glm::dot(ctx.wo_world, ctx.b1),
                              glm::dot(ctx.wo_world, ctx.b2),
                              glm::dot(ctx.wo_world, ctx.N));
    isect i_mut = i;                          // createBxDF takes isect&
    ctx.bxdf = m.createBxDF(i_mut);

    // direct lighting via NEE on delta lights (skip after a specular bounce)
    if (!specularBounce) {
      L += beta * sampleDirect(i, ctx);
    }

    if (bounces >= maxDepth) break;

    // Russian Roulette after warm-up
    if (bounces > traceUI->getRrStartDepth()) {
      double q = std::max(0.0, 1.0 - maxComp(beta));
      if (Sampling::rand1() < q) break;
      beta /= (1.0 - q);
    }

    // Sample BxDF in local frame
    BSDFSample bs = ctx.bxdf->sample_f(ctx.wo_local, Sampling::rand2());
    pdf_b = bs.pdf; // save for MIS weight at next hit
    prev_P = P;   // save for light pdf computation at next hit
    specularBounce = (bs.flags & BxDFFlags::Specular) != 0; // save for NEE at next hit
    if (bs.pdf <= 0.0 || maxComp(bs.brdfValue) == 0.0) break;

    // Transform sampled wi back to world frame
    glm::dvec3 wi_world = ctx.b1 * bs.wi.x + ctx.b2 * bs.wi.y + ctx.N * bs.wi.z;

    // Throughput update: f * |cos| / pdf  (|cos| = |bs.wi.z| in local frame)
    beta *= bs.brdfValue * std::abs(bs.wi.z) / bs.pdf;

    specularBounce = (bs.flags & BxDFFlags::Specular) != 0;

    // Spawn next ray
    ray bounce(ctx.P, wi_world, beta, ray::VISIBILITY);
    bounce.epsilonOffset(wi_world);
    r = bounce;

    if (maxComp(beta) < 1e-12) break;
  }
  return L;
}

// Direct-lighting estimator: pick a light uniformly, sample a point on it,
// evaluate the BSDF at the cached shading point, and weight by visibility.
// Reuses the BxDF and tangent frame already built in pathTrace via `ctx` so
// we don't pay heap-alloc + basis-build twice per intersection.
glm::dvec3 RayTracer::sampleDirect(const isect& i, const ShadingContext& ctx) const {
    const auto& lights = scene->getAllLights();
    if (lights.empty()) return glm::dvec3(0.0);

    // Pick one light uniformly: pmf = 1/N
    int idx = std::min((int)lights.size() - 1,
                       (int)(Sampling::rand1() * lights.size()));
    const Light* light = lights[idx];
    double lightPmf = 1.0 / double(lights.size());

    LightSample ls = light->sampleLi(ctx.P, Sampling::rand2());
    if (ls.pdf <= 0.0 || maxComp(ls.Li) == 0.0) return glm::dvec3(0.0);

    double cosTheta = std::max(0.0, glm::dot(ctx.N, ls.wi));
    if (cosTheta == 0.0) return glm::dvec3(0.0);

    // transform ls.wi from world space into the local shading frame
    glm::dvec3 wi_local = glm::dvec3(glm::dot(ls.wi, ctx.b1),
                                    glm::dot(ls.wi, ctx.b2),
                                    glm::dot(ls.wi, ctx.N));

    glm::dvec3 f = ctx.bxdf->f(ctx.wo_local, wi_local);
    if (maxComp(f) == 0.0) return glm::dvec3(0.0);

    // Visibility via existing shadowAttenuation (handles translucent occluders, portals).
    // The causal ray must be VISIBILITY-typed: shadowAttenuation uses the type
    // to decide which way to apply the self-intersection epsilon offset (it
    // only negates the direction when type != SHADOW). A SHADOW-typed causal
    // ray would push the offset *into* the surface and instantly self-hit.
    ray causal(ctx.P, -ctx.wo_world, glm::dvec3(1.0), ray::VISIBILITY);
    glm::dvec3 vis = light->shadowAttenuation(causal, ctx.P, i);
    if (maxComp(vis) == 0.0) return glm::dvec3(0.0);

    glm::dvec3 contribution = f * ls.Li * vis * cosTheta / (lightPmf * ls.pdf);

    if (light->isDelta()) {
      return contribution;     // delta light -> BSDF can't sample it -> MIS weight = 1
    }

    // MIS for area lights (note: BxDF::pdf takes (wi, wo) per the BxDF interface)
    double bsdf_pdf = ctx.bxdf->pdf(wi_local, ctx.wo_local);
    double full_light_pdf = lightPmf * ls.pdf;
    double w_l = (full_light_pdf * full_light_pdf) / (bsdf_pdf * bsdf_pdf + full_light_pdf * full_light_pdf);
    return contribution * w_l;
}



