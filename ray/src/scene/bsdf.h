#pragma once

#include <glm/glm.hpp>
#include <cmath>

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
    SpecularTransmission = Specular | Transmission,
    SpecularReflectionTransmission = Specular | Reflection | Transmission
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

// Mirror
class SpecularBRDF : public BxDF {
public:
    SpecularBRDF(const glm::dvec3& specularReflectance) : specularReflectance(specularReflectance) {}
    
    glm::dvec3 f(const glm::dvec3& wo, const glm::dvec3& wi) const override {
        return glm::dvec3(0.0);
    }
    
    BSDFSample sample_f(const glm::dvec3& wo, const glm::dvec2& u) const override {
        glm::dvec3 wi = glm::dvec3(-wo.x, -wo.y, wo.z); // mirror across normal in local space
        // 1/cos(theta) cancels the cos factor in Li * f * cos / pdf,
        // so the bounce evaluates to Li * kr (no angle attenuation, as a perfect mirror should).
        glm::dvec3 brdfValue = specularReflectance / std::abs(wi.z);
        return BSDFSample{wi, brdfValue, 1.0, BxDFFlags::SpecularReflection};
    }
    
    double pdf(const glm::dvec3& wi, const glm::dvec3& wo) const override {
        return 0.0;
    }
    
    BxDFFlags flags() const override {
        return BxDFFlags::SpecularReflection;
    }
private:
    glm::dvec3 specularReflectance;

};

// Glass. a reflection lobe and a transmission lobe. Both are specular.
class DielectricBSDF : public BxDF {
public:
    DielectricBSDF(const glm::dvec3& reflectance, const glm::dvec3& transmittance, double interiorIor) : reflectance(reflectance), transmittance(transmittance), interiorIor(interiorIor) {}

    glm::dvec3 f(const glm::dvec3& wo, const glm::dvec3& wi) const override {
        return glm::dvec3(0.0);
    }

    BSDFSample sample_f(const glm::dvec3& wo, const glm::dvec2& u) const override {
        // figure out if we're inside or outside the dielectric
        double cosThetaOutgoing = wo.z;
        bool entering = cosThetaOutgoing > 0.0;
        double etaIncident = entering ? 1.0 : interiorIor;
        double etaTransmitted = entering ? interiorIor : 1.0;
        
        // Compute fresnel reflectance (Schlick's approximation)
        double r0 = (etaIncident - etaTransmitted) / (etaIncident + etaTransmitted);
        r0 = r0 * r0;
        double oneMinusCos = 1.0 - std::abs(cosThetaOutgoing);
        double fresnelReflectance = r0 + (1.0 - r0) * std::pow(oneMinusCos, 5.0);
        
        // Detect TIR
        double sinThetaOutgoingSquared = 1.0 - cosThetaOutgoing * cosThetaOutgoing;
        double etaRatio = etaIncident / etaTransmitted;
        double sinThetaTransmittedSquared = etaRatio * etaRatio * sinThetaOutgoingSquared;
        bool isTotalInternalReflection = sinThetaTransmittedSquared >= 1.0;
        if (isTotalInternalReflection) {
            fresnelReflectance = 1.0; // force all energy to reflect
        }

        // Pick a lobe weighted by Fresnel
        if (u.x < fresnelReflectance) {
            // Reflection branch: mirror across the normal in local frame
            glm::dvec3 sampledIncomingDir(-wo.x, -wo.y, wo.z);
            glm::dvec3 brdfValue = fresnelReflectance * reflectance / std::abs(sampledIncomingDir.z);
            double sampledPdf = fresnelReflectance;
            return BSDFSample{sampledIncomingDir, brdfValue, sampledPdf, BxDFFlags::SpecularReflection};
        } else {
            // Transmission branch: refract through the surface using Snell's law
            // Tangential components scale by etaRatio; z-component comes from Snell
            double cosThetaTransmitted = std::sqrt(1.0 - sinThetaTransmittedSquared);
            // Transmitted ray must end up on the OPPOSITE side from wo
            if (entering) cosThetaTransmitted = -cosThetaTransmitted;
            glm::dvec3 sampledIncomingDir(
                -etaRatio * wo.x,
                -etaRatio * wo.y,
                cosThetaTransmitted
            );
            double oneMinusF = 1.0 - fresnelReflectance;
            glm::dvec3 brdfValue = oneMinusF * transmittance / std::abs(sampledIncomingDir.z);
            double sampledPdf = oneMinusF;
            return BSDFSample{sampledIncomingDir, brdfValue, sampledPdf, BxDFFlags::SpecularTransmission};
        }
    }

    double pdf(const glm::dvec3& wi, const glm::dvec3& wo) const override {
        return 0.0;
    }

    BxDFFlags flags() const override {
        return BxDFFlags::SpecularReflectionTransmission;
    }
private:
    glm::dvec3 reflectance;     // kr from Material
    glm::dvec3 transmittance;   // kt from Material
    double interiorIor;         // index of refraction of the dielectric (e.g. 1.5 for glass). Exterior assumed to be air = 1.0

};