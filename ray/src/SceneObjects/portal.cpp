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
    if (vibeCheck > 0.25) return false;
    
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

ray Portal::transferRay(const ray& incoming, const isect& hit) const {
    // arguments in global space!
    glm::dvec3 localP = this->transform.globalToLocalCoords(incoming.at(hit.getT()));
    glm::dvec3 newGlobalP = this->target->transform.localToGlobalCoords(localP);
    
    glm::dvec3 origin = this->transform.globalToLocalCoords(incoming.getPosition());
    glm::dvec3 localD = this->transform.globalToLocalCoords(incoming.getPosition() + incoming.getDirection()) - origin;
    localD[2] = -localD[2]; // entering A = exiting B
    glm::dvec3 bOrigin = this->target->transform.localToGlobalCoords((glm::dvec3(0.0, 0.0, 0.0)));
    glm::dvec3 newGlobalD = this->target->transform.localToGlobalCoords(localD) - bOrigin;
    newGlobalD = glm::normalize(newGlobalD);
    
    // Offset exit point along the exit direction to clear B's surface.
    ray transferred(newGlobalP, newGlobalD, incoming.getAtten(), incoming.type());
    transferred.epsilonOffset(newGlobalD); // stop self collision
    return transferred;
}
