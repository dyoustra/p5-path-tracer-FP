#include <glm/glm.hpp>
#include <random>
#include <cmath>

#include "constants.h"
#include "sampling.h"

namespace {
    thread_local std::mt19937 rng = std::mt19937(std::random_device()());
    thread_local std::uniform_real_distribution<double> dist = std::uniform_real_distribution<double>(0, 1);
}

// how the math here works: https://claude.ai/share/2b1f998d-5b09-49b7-9190-4cf89f0e3d96
namespace Sampling {
    double rand1() { return dist(rng); }
    glm::dvec2 rand2() {
        double u1 = dist(rng);
        double u2 = dist(rng);
        return glm::dvec2(u1, u2);
    }

    // returns world space direction
    glm::dvec3 sampleUniformHemisphere(const glm::dvec3& n, double& pdf) {
        double u1 = dist(rng);
        double u2 = dist(rng);
        double r = sqrt(1 - (u1 * u1));
        double phi = 2 * RayConstants::PI * u2;
        glm::dvec3 local_dir = glm::dvec3(r * cos(phi), r * sin(phi), u1);
        glm::dvec3 b1, b2;
        orthonormalBasis(n, b1, b2);
        glm::dvec3 world_dir = b1 * local_dir.x + b2 * local_dir.y + n * local_dir.z;
        pdf = 1.0 / (2.0 * RayConstants::PI);
        return world_dir;
    }
    
    // returns world space direction
    glm::dvec3 sampleCosineHemisphere(const glm::dvec3& n, double& pdf) {
        double u1 = dist(rng);
        double u2 = dist(rng);
        double r = sqrt(u1);
        double phi = 2 * RayConstants::PI * u2;
        glm::dvec3 local_dir = glm::dvec3(r * cos(phi), r * sin(phi), sqrt(1 - u1));
        glm::dvec3 b1, b2;
        orthonormalBasis(n, b1, b2);
        glm::dvec3 world_dir = b1 * local_dir.x + b2 * local_dir.y + n * local_dir.z;
        pdf = local_dir.z / RayConstants::PI;
        return world_dir;
    }

    glm::dvec3 sampleCosineHemisphereLocal(const glm::dvec2& u, double& pdf) {
        double r = sqrt(u.x);
        double phi = 2 * RayConstants::PI * u.y;
        glm::dvec3 local_dir(r * cos(phi), r * sin(phi), sqrt(1 - u.x));
        pdf = local_dir.z / RayConstants::PI;
        return local_dir;
    }

    // Taken from https://jcgt.org/published/0006/01/01/ (Building an Orthonormal Basis, Revisited)
    void orthonormalBasis(const glm::dvec3& n, glm::dvec3& b1, glm::dvec3& b2) {
        double sign = copysign(1.0, n.z);
        const double a = -1.0 / (sign + n.z);
        const double b = n.x * n.y * a;
        b1 = glm::dvec3(1.0 + sign * n.x * n.x * a, sign * b, -sign * n.x);
        b2 = glm::dvec3(b, sign + n.y * n.y * a, -n.y);
    }
}