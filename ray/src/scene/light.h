#ifndef __LIGHT_H__
#define __LIGHT_H__

#ifndef _WIN32
#include <algorithm>
using std::max;
using std::min;
#endif

#include "../ui/TraceUI.h"
#include "scene.h"
#include <FL/gl.h>

struct LightSample {
  glm::dvec3 wi;       // direction from shading point P toward the light
  glm::dvec3 Li;       // incident radiance arriving at P along wi (no visibility)
  double     pdf;      // pdf in solid angle, as seen from P
  glm::dvec3 p_light;  // the point on the light we sampled (shadow ray endpoint)
};

class Light : public SceneElement {
public:
  virtual glm::dvec3 shadowAttenuation(const ray &causal_r,
                                       const glm::dvec3 &pos, const isect &i) const = 0;
  virtual double distanceAttenuation(const glm::dvec3 &P) const = 0;
  virtual glm::dvec3 getColor() const = 0;
  virtual glm::dvec3 getDirection(const glm::dvec3 &P) const = 0;

  /*** PATH TRACING STUFF */
  virtual LightSample sampleLi(const glm::dvec3& P, const glm::dvec2& u) const = 0;
  virtual double pdfLi(const glm::dvec3& P, const glm::dvec3& wi) const = 0;
  virtual bool isDelta() const = 0; // a delta light has a dirac delta distribution (think: its a single point or direction, emission is not spread out at all)

protected:
  Light(Scene *scene, const glm::dvec3 &col)
      : SceneElement(scene), color(col) {}

  glm::dvec3 color;

  ray getShadowRay(const glm::dvec3 &point, glm::dvec3 offsetDirection) const {
    /*Returns a ray from the point to the light source, for shadow checking purposes.
      Offsets in direction to avoid self-intersection. */
    glm::dvec3 dir = getDirection(point); // P -> L, already normalized elsewhere
    glm::dvec3 origin = point + RAY_EPSILON * 100 * offsetDirection; // avoid self-intersection
    return ray(origin, dir, glm::dvec3(1.0, 1.0, 1.0), ray::SHADOW);
  }

  const double getDistanceInObject(Scene* scene, const ray &r, const isect &entry) const;
  const double getDistanceInObject(Scene* scene, const ray &r, const isect &entry, bool inside) const;


public:
  virtual void glDrawLight([[maybe_unused]] GLenum lightID) const {}
  virtual void glDrawLight() const {}
};

class DirectionalLight : public Light {
public:
  DirectionalLight(Scene *scene, const glm::dvec3 &orien,
                   const glm::dvec3 &color)
      : Light(scene, color), orientation(glm::normalize(orien)) {}
  virtual glm::dvec3 shadowAttenuation(const ray &causal_r, const glm::dvec3 &pos, const isect &i) const;
  virtual double distanceAttenuation(const glm::dvec3 &P) const;
  virtual glm::dvec3 getColor() const;
  virtual glm::dvec3 getDirection(const glm::dvec3 &P) const;

  virtual LightSample sampleLi(const glm::dvec3& P, const glm::dvec2& u) const;
  virtual double pdfLi(const glm::dvec3& P, const glm::dvec3& wi) const;
  virtual bool isDelta() const;

protected:
  glm::dvec3 orientation;

public:
  void glDrawLight(GLenum lightID) const;
  void glDrawLight() const;
};

class PointLight : public Light {
public:
  PointLight(Scene *scene, const glm::dvec3 &pos, const glm::dvec3 &color,
             float constantAttenuationTerm, float linearAttenuationTerm,
             float quadraticAttenuationTerm)
      : Light(scene, color), position(pos),
        constantTerm(constantAttenuationTerm),
        linearTerm(linearAttenuationTerm),
        quadraticTerm(quadraticAttenuationTerm) {}

  virtual glm::dvec3 shadowAttenuation(const ray &causal_r, const glm::dvec3 &pos, const isect &i) const;
  virtual double distanceAttenuation(const glm::dvec3 &P) const;
  virtual glm::dvec3 getColor() const;
  virtual glm::dvec3 getDirection(const glm::dvec3 &P) const;

  virtual LightSample sampleLi(const glm::dvec3& P, const glm::dvec2& u) const;
  virtual double pdfLi(const glm::dvec3& P, const glm::dvec3& wi) const;
  virtual bool isDelta() const;

  void setAttenuationConstants(float a, float b, float c) {
    constantTerm = a;
    linearTerm = b;
    quadraticTerm = c;
  }

protected:
  glm::dvec3 position;

  // These three values are the a, b, and c in the distance attenuation function
  // (from the slide labelled "Intensity drop-off with distance"):
  //    f(d) = min( 1, 1/( a + b d + c d^2 ) )
  float constantTerm;  // a
  float linearTerm;    // b
  float quadraticTerm; // c

public:
  void glDrawLight(GLenum lightID) const;
  void glDrawLight() const;

protected:
};

class DiffuseAreaLight : public Light {
public:
  DiffuseAreaLight(Scene* scene, const SceneObject* shape);

  // Light interface (Whitted-side; not used in PT but needed for pure-virtual)
  glm::dvec3 shadowAttenuation(const ray& r, const glm::dvec3& pos, const isect& i) const override;
  double     distanceAttenuation(const glm::dvec3& P) const override;
  glm::dvec3 getColor() const override;
  glm::dvec3 getDirection(const glm::dvec3& P) const override;

  // Path Tracing interface
  LightSample sampleLi(const glm::dvec3& P, const glm::dvec2& u) const override;
  double      pdfLi(const glm::dvec3& P, const glm::dvec3& wi) const override;
  bool        isDelta() const override { return false; }

  const SceneObject* getShape() const { return shape; }   // for "ignore self" in shadow tests

private:
  const SceneObject* shape;     // non-owning (Scene owns)
  glm::dvec3 worldNormal;       // precomputed at construction
  double     worldArea;         // precomputed at construction
};

#endif // __LIGHT_H__
