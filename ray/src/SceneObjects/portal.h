#ifndef __PORTAL_H__
#define __PORTAL_H__

#include "../scene/scene.h"
#include "../scene/ray.h"
#include "../scene/material.h"
#include <glm/vec3.hpp>

class Portal : public SceneObject {
public:
enum class PortalType {
    CIRCLE,
    RECTANGLE,
};

private:
Portal* target;
PortalType type;
    
    bool intersectCircle(ray &r, isect &i) const;
    bool intersectRectangle(ray &r, isect &i) const;

public:
    Portal(Scene *scene, Material *mat, PortalType type) : SceneObject(scene, mat) {
        this->type = type;
        this->target = nullptr;
    }
    PortalType getType() const { return type; }
    Portal* getTarget() const { return target; }
    void setTarget(Portal* t) { target = t; }
    
    ray transferRay(const ray& incoming, const isect& hit) const;
    
    virtual bool intersectLocal(ray &r, isect &i) const override;
    virtual bool castsShadow() const override { return false; }
    virtual bool hasBoundingBoxCapability() const override { return true; }
    virtual BoundingBox ComputeLocalBoundingBox() override {
        BoundingBox localbounds;
        localbounds.setMin(glm::dvec3(-0.5f, -0.5f, -RAY_EPSILON));
        localbounds.setMax(glm::dvec3(0.5f, 0.5f, RAY_EPSILON));
        return localbounds;
      }

};

#endif // __PORTAL_H__
