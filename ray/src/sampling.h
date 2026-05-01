#pragma once                                           
#include <glm/glm.hpp>

namespace Sampling {
    glm::dvec3 sampleUniformHemisphere(const glm::dvec3& n, double& pdf);
    glm::dvec3 sampleCosineHemisphere(const glm::dvec3& n, double& pdf);
    void orthonormalBasis(const glm::dvec3& n, glm::dvec3& b1, glm::dvec3& b2);

    // Local-frame variants: assume the surface normal is (0, 0, 1).
    // The returned direction is already in local shading space, and the
    // caller supplies the two uniform [0, 1) samples (rather than pulling
    // from a thread-local RNG). This makes BSDF sampling deterministic and
    // gives the caller control over which random dimensions go where (needed
    // for stratified sampling and MIS).
    glm::dvec3 sampleCosineHemisphereLocal(const glm::dvec2& u, double& pdf);
}
