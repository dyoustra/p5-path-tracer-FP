#pragma once                                           
#include <glm/glm.hpp>

namespace Sampling {
    glm::dvec3 sampleUniformHemisphere(const glm::dvec3& n, double& pdf);
    glm::dvec3 sampleCosineHemisphere(const glm::dvec3& n, double& pdf); 
}
