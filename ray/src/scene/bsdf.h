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
    virtual ~BxDF() = default; // for unique_ptr deletion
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
        if (wi.z <= 0.0 || wo.z <= 0.0) return glm::dvec3(0.0);
        return diffuseReflectance * RayConstants::INV_PI;
    }

    BSDFSample sample_f(const glm::dvec3& wo, const glm::dvec2& u) const override {
        double sampledPdf;
        glm::dvec3 wi = Sampling::sampleCosineHemisphereLocal(u, sampledPdf);
        return BSDFSample{wi, f(wo, wi), sampledPdf, BxDFFlags::DiffuseReflection};
    }

    double pdf(const glm::dvec3& wi, const glm::dvec3& wo) const override {
        return (wi.z > 0) ? wi.z * RayConstants::INV_PI : 0;
   
    }
    
    BxDFFlags flags() const override {
        return BxDFFlags::DiffuseReflection;
    }
private:
    glm::dvec3 diffuseReflectance;
};

class SpecularBRDF : public BxDF {

};

class DielectricBSDF : public BxDF {
    
};