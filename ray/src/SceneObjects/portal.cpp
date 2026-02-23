#include "portal.h"

bool Portal::intersectLocal(ray &r, isect &i) const {
    switch (type) {
        case PortalType::CIRCLE:
            return intersectCircle(r, i);
        case PortalType::RECTANGLE:
            return intersectRectangle(r, i);
        default:
            return false;
    }
}

bool Portal::intersectCircle(ray &r, isect &i) const {
    glm::dvec3 p = r.getPosition();
    glm::dvec3 d = r.getDirection();
    
    // ray is parallel to the plane
    if (d[2] == 0.0) return false;

    double t = -p[2] / d[2];

    if (t <= RAY_EPSILON) return false;
    
    glm::dvec3 P = r.at(t);
    
    double vibeCheck = P[0]*P[0] + P[1]*P[1];
    if (vibeCheck <= 0.25 || vibeCheck >= 0.75) return false;
    
    i.setObject(this);
    i.setMaterial(this->getMaterial());
    i.setT(t);
    if (d[2] > 0.0) {
        i.setN(glm::dvec3(0.0, 0.0, -1.0));
    } else {
        i.setN(glm::dvec3(0.0, 0.0, 1.0));
    }
    
    i.setUVCoordinates(glm::dvec2(P[0] + 0.5, P[1] + 0.5));
    return true;
}

// taken from Square.cpp
bool Portal::intersectRectangle(ray &r, isect &i) const {
    glm::dvec3 p = r.getPosition();
    glm::dvec3 d = r.getDirection();

    if (d[2] == 0.0) return false;

    double t = -p[2] / d[2];

    if (t <= RAY_EPSILON) return false;

    glm::dvec3 P = r.at(t);

    if (P[0] < -0.5 || P[0] > 0.5) return false;
    if (P[1] < -0.5 || P[1] > 0.5) return false;

    i.setObject(this);
    i.setMaterial(this->getMaterial());
    i.setT(t);
    if (d[2] > 0.0) {
        i.setN(glm::dvec3(0.0, 0.0, -1.0));
    } else {
        i.setN(glm::dvec3(0.0, 0.0, 1.0));
    }

    i.setUVCoordinates(glm::dvec2(P[0] + 0.5, P[1] + 0.5));
    return true;
}
