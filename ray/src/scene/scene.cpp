#include <cmath>

#include "../ui/TraceUI.h"
#include "bvh.h"
#include "light.h"
#include "scene.h"
#include "../SceneObjects/Square.h"
#include <glm/gtx/extended_min_max.hpp>
#include <glm/gtx/io.hpp>
#include <iostream>

using namespace std;

extern bool debugMode;

bool Geometry::intersect(ray &r, isect &i) const {
  double tmin, tmax;
  if (hasBoundingBoxCapability() && !(bounds.intersect(r, tmin, tmax)))
    return false;
  // Transform the ray into the object's local coordinate space
  glm::dvec3 pos = transform.globalToLocalCoords(r.getPosition());
  glm::dvec3 dir =
      transform.globalToLocalCoords(r.getPosition() + r.getDirection()) - pos;
  double length = glm::length(dir);
  dir = glm::normalize(dir);
  // Backup World pos/dir, and switch to local pos/dir
  glm::dvec3 Wpos = r.getPosition();
  glm::dvec3 Wdir = r.getDirection();
  r.setPosition(pos);
  r.setDirection(dir);
  bool rtrn = false;
  if (intersectLocal(r, i)) {
    // Transform the intersection point & normal returned back into
    // global space.
    i.setN(transform.localToGlobalCoordsNormal(i.getN()));
    i.setT(i.getT() / length);
    rtrn = true;
  }
  // Restore World pos/dir
  r.setPosition(Wpos);
  r.setDirection(Wdir);
  return rtrn;
}

// TODO: implement
bool Geometry::hasBoundingBoxCapability() const {
  // by default, primitives do not have to specify a bounding box. If this
  // method returns true for a primitive, then either the ComputeBoundingBox()
  // or the ComputeLocalBoundingBox() method must be implemented.

  // If no bounding box capability is supported for an object, that object will
  // be checked against every single ray drawn. This should be avoided whenever
  // possible, but this possibility exists so that new primitives will not have
  // to have bounding boxes implemented for them.
  return true;
}

void Geometry::ComputeBoundingBox() {
  // take the object's local bounding box, transform all 8 points on it,
  // and use those to find a new bounding box.

  BoundingBox localBounds = ComputeLocalBoundingBox();

  glm::dvec3 min = localBounds.getMin();
  glm::dvec3 max = localBounds.getMax();

  glm::dvec4 v, newMax, newMin;

  v = transform.localToGlobalCoords(glm::dvec4(min[0], min[1], min[2], 1));
  newMax = v;
  newMin = v;
  v = transform.localToGlobalCoords(glm::dvec4(max[0], min[1], min[2], 1));
  newMax = glm::max(newMax, v);
  newMin = glm::min(newMin, v);
  v = transform.localToGlobalCoords(glm::dvec4(min[0], max[1], min[2], 1));
  newMax = glm::max(newMax, v);
  newMin = glm::min(newMin, v);
  v = transform.localToGlobalCoords(glm::dvec4(max[0], max[1], min[2], 1));
  newMax = glm::max(newMax, v);
  newMin = glm::min(newMin, v);
  v = transform.localToGlobalCoords(glm::dvec4(min[0], min[1], max[2], 1));
  newMax = glm::max(newMax, v);
  newMin = glm::min(newMin, v);
  v = transform.localToGlobalCoords(glm::dvec4(max[0], min[1], max[2], 1));
  newMax = glm::max(newMax, v);
  newMin = glm::min(newMin, v);
  v = transform.localToGlobalCoords(glm::dvec4(min[0], max[1], max[2], 1));
  newMax = glm::max(newMax, v);
  newMin = glm::min(newMin, v);
  v = transform.localToGlobalCoords(glm::dvec4(max[0], max[1], max[2], 1));
  newMax = glm::max(newMax, v);
  newMin = glm::min(newMin, v);

  bounds.setMax(glm::dvec3(newMax));
  bounds.setMin(glm::dvec3(newMin));
}

Scene::Scene() { ambientIntensity = glm::dvec3(0, 0, 0); }

Scene::~Scene() {
  for (auto &obj : objects)
    delete obj;
  for (auto &light : lights)
    delete light;
}

void Scene::add(Geometry *obj) {
  obj->ComputeBoundingBox();
  sceneBounds.merge(obj->getBoundingBox());
  objects.emplace_back(obj);
}

void Scene::add(Light *light) { lights.emplace_back(light); }

void Scene::buildBVH() {
  for (auto &obj : objects) {
    // build any needed sub-object BVHs
    // for now, means Trimesh bbox -> TrimeshFace BVH
    obj->buildAccelStructure();
  }

  // Note: For extra performance, if we don't add more geometry objects,
  // just use the objects vector directly. They all have bounding boxes.
  std::vector<Geometry *> bvhObjects;
  bvhObjects.reserve(objects.size());
  for (auto &obj : objects) {
    if (obj->hasBoundingBoxCapability()) {
      bvhObjects.push_back(obj);
    }
  }
  
  if (debugMode) {
    printf("Building BVH with %d objects\n", bvhObjects.size());
  }
  if (!bvhObjects.empty()) {
    bvh = std::make_unique<BVHNode<Geometry*>>(std::move(bvhObjects));
  }
  if (debugMode) {
    printf("BVH built\n");
    bvh->debug("bvh_debug.txt");
  }
}

bool Scene::intersect(ray &r, isect &i) const {
  bool have_one = false;
  if (bvh) {
    have_one = bvh->intersect(r, i);
  } else {
    for (const auto &obj : objects) {
      isect cur;
      if (obj->intersect(r, cur)) {
        if (!have_one || (cur.getT() < i.getT())) {
          i = cur;
          have_one = true;
        }
      }
    }
  }
  if (!have_one)
    i.setT(1000.0);
  if (TraceUI::m_debug) {
    addToIntersectCache(std::make_pair(new ray(r), new isect(i)));
  }
  return have_one;
}

TextureMap *Scene::getTexture(string name) {
  auto itr = textureCache.find(name);
  if (itr == textureCache.end()) {
    textureCache[name].reset(new TextureMap(name));
    return textureCache[name].get();
  }
  return itr->second.get();
}

void Scene::buildAreaLights() {
  for (Geometry* g : objects) {
    SceneObject* obj = dynamic_cast<SceneObject*>(g);
    if (!obj || !obj->getMaterial().Emis()) continue;
    if (!dynamic_cast<Square*>(obj)) continue; // for now, we only support square area lights
    add(new DiffuseAreaLight(this, obj));
  }
}

const Light* Scene::findAreaLightForObject(const SceneObject* obj) const {
  for (Light* l : lights) {
    if (auto* al = dynamic_cast<DiffuseAreaLight*>(l)) {
      if (al->getShape() == obj) {
        return al;
      }
    }
  }
  return nullptr;
}
