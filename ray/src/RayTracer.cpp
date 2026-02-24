// The main ray tracer.

#include <_stdlib.h>
#pragma warning(disable : 4786)

#include "RayTracer.h"
#include "scene/light.h"
#include "scene/material.h"
#include "scene/ray.h"
#include "SceneObjects/portal.h"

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
#include <random>

#include <fstream>
#include <iostream>

using namespace std;
extern TraceUI *traceUI;
bool debugMode = false;

enum class AASamplingMethod {
  Jittered, // random offset [0, 1)
  Centered, // 0.5 offset
};

AASamplingMethod aaSamplingMethod = AASamplingMethod::Jittered;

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
  
  // Traces the ray through the scene and returns the color
  double dummy;
  double threshValue = traceUI->getThreshold();
  glm::dvec3 threshold = glm::dvec3(threshValue, threshValue, threshValue);
  glm::dvec3 ret = traceRay(r, threshold, traceUI->getDepth(), traceUI->getPortalDepth(), dummy);
  
  // Clamps the returned color vec3 to the range [0, 1]
  ret = glm::clamp(ret, 0.0, 1.0);
  return ret;
}

// Converts the pixel coordinates to normalized window coordinates (buffer) and traces the ray.
// Writes the color to the buffer, stores at bytes 0-255 for each color channel.
glm::dvec3 RayTracer::tracePixel(int i, int j) {
  glm::dvec3 col(0, 0, 0);

  if (!sceneLoaded())
    return col;

  double x = double(i) / double(buffer_width);
  double y = double(j) / double(buffer_height);

  unsigned char *pixel = buffer.data() + (i + j * buffer_width) * 3;
  col = trace(x, y);

  pixel[0] = (int)(255.0 * col[0]);
  pixel[1] = (int)(255.0 * col[1]);
  pixel[2] = (int)(255.0 * col[2]);
  return col;
}

#define VERBOSE 0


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
    : scene(nullptr), buffer(0), thresh(0), buffer_width(0), buffer_height(0),
      m_bBufferReady(false) {
}

RayTracer::~RayTracer() {}

void RayTracer::getBuffer(unsigned char *&buf, int &w, int &h) {
  buf = buffer.data();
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

  return true;
}


// Initializes local RT.h variables. If we add more, we can set them up here.
void RayTracer::traceSetup(int w, int h) {
  size_t newBufferSize = w * h * 3;
  if (newBufferSize != buffer.size()) {
    bufferSize = newBufferSize;
    buffer.resize(bufferSize);
  }
  buffer_width = w;
  buffer_height = h;
  std::fill(buffer.begin(), buffer.end(), 0);
  m_bBufferReady = true;

  /*
   * Sync with TraceUI
   */

  threads = traceUI->getThreads();
  block_size = traceUI->getBlockSize();
  thresh = traceUI->getThreshold();
  samples = traceUI->getSuperSamples();
  aaThresh = traceUI->getAaThreshold();
  // additonal implementations here
  
  // Create bvh tree here
  if (traceUI->bvhSwitch()) {
    scene->buildBVH();
  }
}

/*
 * RayTracer::traceImage
 *
 *	Trace the image and store the pixel data in RayTracer::buffer.
 *
 *	Arguments:
 *		w:	width of the image buffer
 *		h:	height of the image buffer
 *
 */
void RayTracer::traceImage(int w, int h) {
  // Always call traceSetup before rendering anything.
  traceSetup(w, h);
  for (int i = 0; i < w; i++) {
    for (int j = 0; j < h; j++) {
      tracePixel(i, j);
    }
  }
  
  // TODO: YOUR CODE HERE
  // FIXME: Start one or more threads for ray tracing
  // create a number of worker threads up to the local thread limit, then start them.
  // they should each be assigned a block of pixels to trace, divided equaly using the window size
  // (can get from buffer_width and buffer_height).
  // each thread should call tracePixel for each pixel in its block.
  // When done, mark thread as done (some func or variable for synchronization).
  // TIPS: Ideally, the traceImage should be executed asynchronously,
  //       i.e. returns IMMEDIATELY after working threads are launched.
  //       An asynchronous traceImage lets the GUI update your results
  //       while rendering.
}

// Anti-aliasing, called after traceImage is done.
int RayTracer::aaImage() {
  if (!traceUI->aaSwitch()) {
    return 0;
  }
  
  // Initialize the random number generator and distribution for each thread.
  static thread_local std::mt19937 generator(std::random_device{}());
  std::uniform_real_distribution<double> distribution(0.0, 1.0);  
  int aaCount = 0;
  for (int i = 0; i < buffer_width; i++) {
    for (int j = 0; j < buffer_height; j++) {
        // The "adaptive" part of adaptive super sampling means do expensive super sampling only if the difference
        // in color between neighboring pixels is greater than TraceUI.getAaThreshold().
      glm::dvec3 color = getPixel(i, j);
      bool triggeredAA = false;
      if (i > 0) {
        glm::dvec3 colorLeft = getPixel(i - 1, j);
        if (glm::length(color - colorLeft) > aaThresh) triggeredAA = true;
      }
      if (j > 0) {
        glm::dvec3 colorAbove = getPixel(i, j - 1);
        if (glm::length(color - colorAbove) > aaThresh) triggeredAA = true;
      }
      if (i < buffer_width - 1) {
        glm::dvec3 colorRight = getPixel(i + 1, j);
        if (glm::length(color - colorRight) > aaThresh) triggeredAA = true;
      }
      if (j < buffer_height - 1) {
        glm::dvec3 colorBelow = getPixel(i, j + 1);
        if (glm::length(color - colorBelow) > aaThresh) triggeredAA = true;
      }
      
      if (triggeredAA) {
        // Divide each pixel into samples x samples grid,
        // trace each of the sub-pixels, and average the results.
        // then replace the original pixel color with the averaged result.
        
        glm::dvec3 aggregatedColor = glm::dvec3(0.0, 0.0, 0.0);
        for (int k = 0; k < samples; k++) {
          for (int l = 0; l < samples; l++) {
            double x, y;
            // Each sub-pixel cell spans from (k/samples, l/samples) to ((k+1)/samples, (l+1)/samples)
            // within the pixel. Place the sample at a random location within that cell.
            if (aaSamplingMethod == AASamplingMethod::Centered) {
              x = i + (k + 0.5) / samples;
              y = j + (l + 0.5) / samples;
            } else if (aaSamplingMethod == AASamplingMethod::Jittered) {
              x = i + (k + distribution(generator)) / samples;
              y = j + (l + distribution(generator)) / samples;
            }
            // have to normalize x and y to be in the range [0, 1] for trace() (works in buffer coordinates, not pixel coordinates)
            aggregatedColor += trace(x / buffer_width, y / buffer_height); // trace doesn't write to buffer, tracePixel does
          }
        }
         glm::dvec3 averagedColor = aggregatedColor / (double)(samples * samples);
         setPixel(i, j, averagedColor);
         aaCount++;
      }
    }
  }

  // Return the number of pixels that were anti-aliased. for internal purposes, result not used.
  return aaCount;
}

// Checks if the rendering process is done.
bool RayTracer::checkRender() {
  // TODO: YOUR CODE HERE
  // FIXME: Return true if tracing is done.
  //        This is a helper routine for GUI.
  // TIPS: Introduce an array to track the status of each worker thread.
  //       This array is maintained by the worker threads.
  return true;
}

// Waits for the rendering process to finish.
void RayTracer::waitRender() {
  // TODO: YOUR CODE HERE
  // FIXME: Wait until the rendering process is done.
  //        This function is essential if you are using an asynchronous
  //        traceImage implementation.
  //
  // TIPS: Join all worker threads here.
}

glm::dvec3 RayTracer::getPixel(int i, int j) {
  unsigned char *pixel = buffer.data() + (i + j * buffer_width) * 3;
  return glm::dvec3((double)pixel[0] / 255.0, (double)pixel[1] / 255.0,
                    (double)pixel[2] / 255.0);
}

void RayTracer::setPixel(int i, int j, glm::dvec3 color) {
  unsigned char *pixel = buffer.data() + (i + j * buffer_width) * 3;

  pixel[0] = (int)(255.0 * color[0]);
  pixel[1] = (int)(255.0 * color[1]);
  pixel[2] = (int)(255.0 * color[2]);
}
