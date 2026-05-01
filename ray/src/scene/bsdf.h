#pragma once

#include <glm/glm.hpp>

#include "../constants.h"
#include "../sampling.h"

// We use a bitfield to store flag data to track overlap.
// Check if a flag is set using bitwise AND (&).
enum BxDFFlags : unsigned int {
    None = 0,
    // Hemisphere axis
    Reflection = 1 << 0, // wi and wo are on the same side of the surface
    Transmission = 1 << 1, // wi and wo are on opposite sides of the surface
    // Distribution axis
    Diffuse = 1 << 2, // Smooth, finite over hemisphere
    Specular = 1 << 3, // Concentrated at a single direction
    
    DiffuseReflection   = Diffuse | Reflection,
    SpecularReflection  = Specular | Reflection,
    SpecularTransmission = Specular | Transmission
};

// BSDF: Bidirectional Scattering Distribution Function
// If light comes from wi and exits towards wo, how much of it bounces that way?
struct BSDFSample {
    glm::dvec3 wi; // incoming light
    glm::dvec3 brdfValue; // BRDF value at (wo, wi)
    double pdf;
    BxDFFlags flags; // the lobe type
};

// All parameters are in local shading space
// normal is (0,0,1), cos θ = wi.z
class BxDF {
public:
    virtual glm::dvec3 f(const glm::dvec3& wo, const glm::dvec3& wi) const = 0;
    virtual BSDFSample sample_f(const glm::dvec3& wo, const glm::dvec2& u) const = 0;
    virtual double pdf(const glm::dvec3& wi, const glm::dvec3& wo) const = 0;
    virtual BxDFFlags flags() const = 0;
};

// Lambertian (diffuse) BSDF
class LambertianBRDF : public BxDF {
public:
    LambertianBRDF(const glm::dvec3& diffuseReflectance) : diffuseReflectance(diffuseReflectance) {}
    
    glm::dvec3 f(const glm::dvec3& wo, const glm::dvec3& wi) const override {
        return diffuseReflectance * (1.0 / RayConstants::PI);
    }

    BSDFSample sample_f(const glm::dvec3& wo, const glm::dvec2& u) const override {
        double pdf;
        glm::dvec3 wi = Sampling::sampleCosineHemisphere(glm::dvec3(0,0,1), pdf);
        return BSDFSample{wi, f(wo, wi), pdf, BxDFFlags::Diffuse};
    }

    double pdf(const glm::dvec3& wi, const glm::dvec3& wo) const override {
        if (wi.z > 0) {
            return wi.z / RayConstants::PI;
        } else return 0; // wi is below the horizon
    }
    
    BxDFFlags flags() const override {
        return BxDFFlags::Diffuse;
    }
private:
    glm::dvec3 diffuseReflectance; // diffuse reflectance
};

class SpecularBRDF : public BxDF {

};

class DielectricBSDF : public BxDF {
    
};