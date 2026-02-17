#include "cubeMap.h"
#include "../scene/material.h"
#include "../ui/TraceUI.h"
#include "ray.h"
extern TraceUI *traceUI;

int getFace(const glm::dvec3 &dir) {
  // returns the index of the cubeMap face that the ray direction intersects with
  // 0 is x pos, 1 is x neg, 2 is y pos, 3 is y neg, 4 is z pos, 5 is z neg
  // the dominant component determines the face 
  double absX = std::fabs(dir.x);
  double absY = std::fabs(dir.y);
  double absZ = std::fabs(dir.z);
  if (absX >= absY && absX >= absZ) {
    return dir.x > 0 ? 0 : 1; // the ray is going TOWARDS the positive x face, so we want negx face (look FROM negative x)
  } else if (absY >= absZ) {
    return dir.y > 0 ? 2 : 3;
  } else {
    return dir.z > 0 ? 5 : 4;
  }
}

glm::dvec2 getUV(int faceIndex, const glm::dvec3 &dir) {
  double absX = std::fabs(dir.x);
  double absY = std::fabs(dir.y);
  double absZ = std::fabs(dir.z);
  double u, v;
  if (faceIndex == 0) { // x pos
    u = 0.5 * (1.0 + dir.z / absX);
    v = 0.5 * (1.0 + dir.y / absX);
  } else if (faceIndex == 1) { // x neg
    u = 0.5 * (1.0 - dir.z / absX);
    v = 0.5 * (1.0 + dir.y / absX);
  } else if (faceIndex == 2) { // y pos
    u = 0.5 * (1.0 + dir.x / absY);
    v = 0.5 * (1.0 + dir.z / absY);
  } else if (faceIndex == 3) { // y neg
    u = 0.5 * (1.0 + dir.x / absY);
    v = 0.5 * (1.0 - dir.z / absY);
  } else if (faceIndex == 4) { // z pos
    u = 0.5 * (1.0 + dir.x / absZ);
    v = 0.5 * (1.0 + dir.y / absZ);
  } else { // z neg
    u = 0.5 * (1.0 - dir.x / absZ);
    v = 0.5 * (1.0 + dir.y / absZ);
  }
  return glm::dvec2(u, v);
}

glm::dvec3 CubeMap::getColor(ray r) const {
  // returns the color of the cubeMap in the direction of the ray r

  // NOTE: since the cubeMap is centered at the origin, we can just use the ray direction 
  // to determine the face and (u, v) coordinates
  glm::dvec3 dir = glm::normalize(r.getDirection());
  int faceIndex = getFace(dir);
  TextureMap *faceMap = tMap[faceIndex].get();
  if (!faceMap) {
    return glm::dvec3(0, 0, 0); // default to black if no texture map for this face
  }
  glm::dvec2 uv = getUV(faceIndex, dir);
  return faceMap->getMappedValue(uv);
}

CubeMap::CubeMap() {}

CubeMap::~CubeMap() {}

void CubeMap::setNthMap(int n, TextureMap *m) {
  if (m != tMap[n].get())
    tMap[n].reset(m);
}
