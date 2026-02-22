#pragma once

#include <glm/vec3.hpp>
class ray;

class BoundingBox {
  bool bEmpty;
  bool dirty;
  glm::dvec3 bmin;
  glm::dvec3 bmax;
  double bArea = 0.0;
  double bVolume = 0.0;

public:
  BoundingBox();
  BoundingBox(glm::dvec3 bMin, glm::dvec3 bMax);

  glm::dvec3 getMin() const { return bmin; }
  glm::dvec3 getMax() const { return bmax; }
  glm::dvec3 getCenter() const { return (bmin + bmax) / 2.0; }
  bool isEmpty() { return bEmpty; }
  void setEmpty() { bEmpty = true; }

  void setMin(glm::dvec3 bMin) {
    bmin = bMin;
    dirty = true;
    bEmpty = false;
  }
  void setMax(glm::dvec3 bMax) {
    bmax = bMax;
    dirty = true;
    bEmpty = false;
  }

  void setMin(int i, double val) {
    if (i >= 0 && i <= 2) {
      bmin[i] = val;
      bEmpty = false;
    }
  }

  void setMax(int i, double val) {
    if (i >= 0 && i <= 2) {
      bmax[i] = val;
      bEmpty = false;
    }
  }
  
  int getLongestAxis() const {
    glm::dvec3 diff = bmax - bmin;
    if (diff[0] > diff[1] && diff[0] > diff[2]) return 0; // x axis is longest
    if (diff[1] > diff[0] && diff[1] > diff[2]) return 1; // y axis is longest
    return 2; // z axis is longest or all equal
  }

  // Does this bounding box intersect the target?
  bool intersects(const BoundingBox &target) const;

  // does the box contain this point?
  bool intersects(const glm::dvec3 &point) const;

  // if the ray hits the box, put the "t" value of the intersection closest to
  // the origin in tMin and the "t" value of the far intersection in tMax and
  // return true, else return false.
  bool intersect(const ray &r, double &tMin, double &tMax) const;

  double area();
  double volume();
  void merge(const BoundingBox &bBox);
};
