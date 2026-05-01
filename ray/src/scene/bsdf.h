#pragma once

#include <glm/glm.hpp>
#include <cmath>
#include <random>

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
    Specular = 1 << 3, // Concentrated at a single direction (delta lobe)
    Glossy = 1 << 4,  // Sharp but finite — microfacet BRDFs (rough metal, rough glass)

    DiffuseReflection   = Diffuse | Reflection,
    SpecularReflection  = Specular | Reflection,
    SpecularTransmission = Specular | Transmission,
    SpecularReflectionTransmission = Specular | Reflection | Transmission,
    GlossyReflection = Glossy | Reflection,
    GlossyReflectionTransmission = Glossy | Reflection | Transmission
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

// MARK: GGX (Trowbridge-Reitz) microfacet primitives.
// Used for ConductorBRDF and RoughDielectricBSDF.
// All directions are in the local shading frame (normal = +z).
// The half-vector h = normalize(wi + wo) for reflection.
namespace Microfacet {
    // Trowbridge-Reitz Normal Distribution Function.
    // Returns the density of microfacets oriented toward h.
    // Formula: D(h) = alpha^2 / (pi * ((h.z^2 * (alpha^2 - 1)) + 1)^2)
    inline double D_GGX(const glm::dvec3& h, double alpha) {
        if (h.z <= 0.0) return 0.0;
        double innerDenom = ((h.z * h.z) * (alpha * alpha - 1)) + 1;
        return (alpha * alpha) / (RayConstants::PI * (innerDenom * innerDenom));
    }

    // Smith G1 masking term for GGX.
    // Returns the fraction of microfacets visible from direction w (not occluded by neighboring microfacets)
    // Compact form: G1(w) = 2|w.z| / (|w.z| + sqrt(alpha^2 + (1-alpha^2) * w.z^2))
    inline double G1_SmithGGX(const glm::dvec3& w, double alpha) {
        double sqrtTerm = std::sqrt(alpha * alpha + (1 - alpha * alpha) * (w.z * w.z));
        return 2 * std::abs(w.z) / (std::abs(w.z) + sqrtTerm);
    }

    // Bidirectional masking-shadowing (separable Smith approximation).
    inline double G_Smith(const glm::dvec3& wi, const glm::dvec3& wo, double alpha) {
        return G1_SmithGGX(wi, alpha) * G1_SmithGGX(wo, alpha);
    }

    // Heitz 2018 — sampling the GGX visible-NDF.
    // Given outgoing direction wo (in local frame) and 2 uniform samples u,
    // returns a half-vector h sampled proportional to D(h) * G1(wo) * <wo,h>.
    // Sampling only the *visible* microfacets (rather than D(h) directly)
    // dramatically lowers variance — every sample produces a valid wi.
    inline glm::dvec3 sampleGGXVNDF(const glm::dvec3& wo, double alpha, const glm::dvec2& u) {
        // 1. Stretch view direction by alpha to map ellipsoid → hemisphere
        glm::dvec3 stretchedWo = glm::normalize(glm::dvec3(alpha * wo.x, alpha * wo.y, wo.z));

        // 2. Build orthonormal basis around stretchedWo
        double lenSq = stretchedWo.x * stretchedWo.x + stretchedWo.y * stretchedWo.y;
        glm::dvec3 t1 = (lenSq > 0.0)
            ? glm::dvec3(-stretchedWo.y, stretchedWo.x, 0.0) / std::sqrt(lenSq)
            : glm::dvec3(1.0, 0.0, 0.0);
        glm::dvec3 t2 = glm::cross(stretchedWo, t1);

        // 3. Sample point on a disk, biased toward stretchedWo's direction
        double r = std::sqrt(u.x);
        double phi = 2.0 * RayConstants::PI * u.y;
        double p1 = r * std::cos(phi);
        double p2 = r * std::sin(phi);
        double s = 0.5 * (1.0 + stretchedWo.z);
        p2 = (1.0 - s) * std::sqrt(1.0 - p1 * p1) + s * p2;

        // 4. Lift disk sample onto stretched hemisphere
        glm::dvec3 stretchedH = p1 * t1 + p2 * t2 + std::sqrt(std::max(0.0, 1.0 - p1 * p1 - p2 * p2)) * stretchedWo;

        // 5. Unstretch back to original space
        return glm::normalize(glm::dvec3(alpha * stretchedH.x,
                                         alpha * stretchedH.y,
                                         std::max(0.0, stretchedH.z)));
    }

    // Schlick's Fresnel approximation for conductors.
    // F0 is the reflectance at normal incidence (the metal's tint).
    // cosTheta is the angle between wo and the half-vector h.
    inline glm::dvec3 fresnelSchlickConductor(const glm::dvec3& F0, double cosTheta) {
        double oneMinusCos = 1.0 - cosTheta;
        double oneMinusCos5 = oneMinusCos * oneMinusCos * oneMinusCos * oneMinusCos * oneMinusCos;
        return F0 + (glm::dvec3(1.0) - F0) * oneMinusCos5;
    }

    // Schlick's Fresnel approximation for dielectrics.
    // Returns the scalar reflection probability when light traveling through
    // medium etaIncident hits a microfacet, with cosTheta being the angle
    // between the outgoing ray and the microfacet normal h (i.e., dot(wo, h)).
    inline double fresnelSchlickDielectric(double cosTheta, double etaIncident, double etaTransmitted) {
        double r0 = (etaIncident - etaTransmitted) / (etaIncident + etaTransmitted);
        r0 = r0 * r0;
        return r0 + (1.0 - r0) * std::pow(1.0 - std::abs(cosTheta), 5.0);
    }
}

// Rough metal — GGX microfacet BRDF with Schlick Fresnel.
// As alpha -> 0 this approaches SpecularBRDF (mirror) with F0 tint.
class ConductorBRDF : public BxDF {
public:
    ConductorBRDF(const glm::dvec3& F0, double alpha) : F0(F0), alpha(alpha) {}

    // Formula: f = D(h) * G(wi, wo) * F(wo·h) / (4 * |wi.z| * |wo.z|)
    glm::dvec3 f(const glm::dvec3& wo, const glm::dvec3& wi) const override {
        // Early out if wi or wo is below the horizon (return dvec3(0)).
        if (wi.z <= 0.0 || wo.z <= 0.0) return glm::dvec3(0.0);
        // Compute the half-vector h = normalize(wi + wo).
        glm::dvec3 h = glm::normalize(wi + wo);
        // Compute the microfacet BRDF.
        double D = Microfacet::D_GGX(h, alpha);
        double G = Microfacet::G_Smith(wi, wo, alpha);
        glm::dvec3 F = Microfacet::fresnelSchlickConductor(F0, glm::dot(wo, h));
        return (D * G * F) / (4.0 * std::abs(wi.z) * std::abs(wo.z));
    }

    BSDFSample sample_f(const glm::dvec3& wo, const glm::dvec2& u) const override {
        if (wo.z <= 0.0) return BSDFSample{glm::dvec3(0.0), glm::dvec3(0.0), 0.0, BxDFFlags::None};

        // Sample a half-vector from the visible NDF, then reflect wo about it.
        glm::dvec3 h = Microfacet::sampleGGXVNDF(wo, alpha, u);
        glm::dvec3 wi = glm::reflect(-wo, h); // = 2*(wo·h)*h - wo

        if (wi.z <= 0.0) return BSDFSample{wi, glm::dvec3(0.0), 0.0, BxDFFlags::None};

        // pdf transforms: pdf(h) = D · G1(wo) · (wo·h) / wo.z
        // pdf(wi) = pdf(h) / (4·(wo·h)) = D · G1(wo) / (4 · wo.z)
        double D = Microfacet::D_GGX(h, alpha);
        double G1_wo = Microfacet::G1_SmithGGX(wo, alpha);
        double sampledPdf = D * G1_wo / (4.0 * wo.z);

        return BSDFSample{wi, f(wo, wi), sampledPdf, BxDFFlags::GlossyReflection};
    }

    double pdf(const glm::dvec3& wi, const glm::dvec3& wo) const override {
        if (wi.z <= 0.0 || wo.z <= 0.0) return 0.0;
        glm::dvec3 h = wi + wo;
        if (glm::dot(h, h) == 0.0) return 0.0;
        h = glm::normalize(h);
        double D = Microfacet::D_GGX(h, alpha);
        double G1_wo = Microfacet::G1_SmithGGX(wo, alpha);
        return D * G1_wo / (4.0 * wo.z);
    }

    BxDFFlags flags() const override {
        return BxDFFlags::GlossyReflection;
    }
private:
    glm::dvec3 F0;   // reflectance at normal incidence (metal tint, e.g. gold = (1.0, 0.86, 0.57))
    double alpha;    // GGX roughness; 0 = mirror, 1 = very rough
};


// Rough glass — GGX microfacet BSDF with two lobes (reflection + refraction)
// weighted by dielectric Fresnel. As alpha -> 0 this approaches DielectricBSDF.
//
// Conventions:
//   - wo, wi both point AWAY from the surface (PBRT outgoing convention).
//   - wo.z and wi.z have the SAME sign for reflection, OPPOSITE signs for transmission.
//   - To handle rays starting from inside the dielectric (wo.z < 0), we flip
//     into a "canonical" frame where wo.z > 0, do the math, then unflip wi.
//     Inside that canonical frame: etaUpper is the IOR on wo's side, etaLower
//     is the IOR on the other side. Whether upper = air or glass depends on
//     whether we flipped.
class RoughDielectricBSDF : public BxDF {
public:
    RoughDielectricBSDF(const glm::dvec3& reflectance,
                        const glm::dvec3& transmittance,
                        double interiorIor,
                        double alpha)
        : reflectance(reflectance),
          transmittance(transmittance),
          interiorIor(interiorIor),
          alpha(alpha) {}

    glm::dvec3 f(const glm::dvec3& wo, const glm::dvec3& wi) const override {
        if (wo.z == 0.0 || wi.z == 0.0) return glm::dvec3(0.0);

        // Flip into canonical frame (woC.z > 0). f is symmetric under this
        // flip because all the relevant quantities use absolute values.
        const bool flipped = wo.z < 0.0;
        const glm::dvec3 woC = flipped ? -wo : wo;
        const glm::dvec3 wiC = flipped ? -wi : wi;
        const double etaUpper = flipped ? interiorIor : 1.0;
        const double etaLower = flipped ? 1.0 : interiorIor;

        const bool isReflect = wiC.z > 0.0;

        // Half-vector. For reflection h = normalize(wi+wo). For transmission
        // h = -normalize(etaUpper*wo + etaLower*wi) — the IOR-weighted form
        // that satisfies Snell's law per microfacet.
        glm::dvec3 hUnnorm = isReflect
            ? (woC + wiC)
            : -(etaUpper * woC + etaLower * wiC);
        if (glm::dot(hUnnorm, hUnnorm) == 0.0) return glm::dvec3(0.0);
        glm::dvec3 h = glm::normalize(hUnnorm);
        if (h.z < 0.0) h = -h;

        const double cosThetaWoH = glm::dot(woC, h);
        if (cosThetaWoH <= 0.0) return glm::dvec3(0.0);

        const double D = Microfacet::D_GGX(h, alpha);
        const double G = Microfacet::G_Smith(woC, wiC, alpha);
        const double F = Microfacet::fresnelSchlickDielectric(cosThetaWoH, etaUpper, etaLower);

        if (isReflect) {
            return F * D * G * reflectance / (4.0 * woC.z * wiC.z);
        }
        // Transmission BTDF (Walter et al. 2007 eq. 21):
        //   f_t = (1-F) · D · G · |wi·h|·|wo·h| · etaLower² /
        //         (|wi.z|·|wo.z| · (etaUpper·(wo·h) + etaLower·(wi·h))²) · kt
        const double cosThetaWiH = glm::dot(wiC, h);
        const double denom = etaUpper * cosThetaWoH + etaLower * cosThetaWiH;
        if (denom == 0.0) return glm::dvec3(0.0);
        const double jacobian = etaLower * etaLower * std::abs(cosThetaWiH) * cosThetaWoH
                                / (denom * denom);
        return (1.0 - F) * D * G * transmittance * jacobian
               / (woC.z * std::abs(wiC.z));
    }

    BSDFSample sample_f(const glm::dvec3& wo, const glm::dvec2& u) const override {
        if (wo.z == 0.0) return BSDFSample{glm::dvec3(0.0), glm::dvec3(0.0), 0.0, BxDFFlags::None};

        const bool flipped = wo.z < 0.0;
        const glm::dvec3 woC = flipped ? -wo : wo;
        const double etaUpper = flipped ? interiorIor : 1.0;
        const double etaLower = flipped ? 1.0 : interiorIor;

        // Sample microfacet normal from VNDF.
        const glm::dvec3 h = Microfacet::sampleGGXVNDF(woC, alpha, u);
        const double cosThetaWoH = glm::dot(woC, h);
        if (cosThetaWoH <= 0.0)
            return BSDFSample{glm::dvec3(0.0), glm::dvec3(0.0), 0.0, BxDFFlags::None};

        const double F = Microfacet::fresnelSchlickDielectric(cosThetaWoH, etaUpper, etaLower);

        // Lobe selection needs a 3rd uniform random — VNDF already consumed
        // u.x and u.y. PBRT's Sample_f signature takes 3 uniforms for this
        // reason. Until we extend our BxDF interface, pull a fresh random
        // from a thread-local RNG. TODO: change BxDF::sample_f to take 3
        // uniforms and pass it down explicitly.
        static thread_local std::mt19937 lobeRng{std::random_device{}()};
        static thread_local std::uniform_real_distribution<double> lobeDist(0.0, 1.0);
        const double selector = lobeDist(lobeRng);

        if (selector < F) {
            // Reflection lobe
            const glm::dvec3 wiC = glm::reflect(-woC, h);
            if (wiC.z <= 0.0) return BSDFSample{glm::dvec3(0.0), glm::dvec3(0.0), 0.0, BxDFFlags::None};

            const double D = Microfacet::D_GGX(h, alpha);
            const double G1_wo = Microfacet::G1_SmithGGX(woC, alpha);
            const double sampledPdf = F * D * G1_wo / (4.0 * woC.z);

            const glm::dvec3 wi = flipped ? -wiC : wiC;
            return BSDFSample{wi, f(wo, wi), sampledPdf, BxDFFlags::GlossyReflection};
        }
        // Transmission lobe — refract woC through h. glm::refract returns
        // the zero vector on TIR.
        const double eta = etaUpper / etaLower;
        const glm::dvec3 wiC = glm::refract(-woC, h, eta);
        if (glm::dot(wiC, wiC) == 0.0 || wiC.z >= 0.0) {
            // TIR on this microfacet — surface absorbs the sample.
            return BSDFSample{glm::dvec3(0.0), glm::dvec3(0.0), 0.0, BxDFFlags::None};
        }

        const double cosThetaWiH = glm::dot(wiC, h);
        const double denom = etaUpper * cosThetaWoH + etaLower * cosThetaWiH;
        if (denom == 0.0) return BSDFSample{glm::dvec3(0.0), glm::dvec3(0.0), 0.0, BxDFFlags::None};

        const double D = Microfacet::D_GGX(h, alpha);
        const double G1_wo = Microfacet::G1_SmithGGX(woC, alpha);
        const double dhdwi = etaLower * etaLower * std::abs(cosThetaWiH) / (denom * denom);
        const double sampledPdf = (1.0 - F) * D * G1_wo * cosThetaWoH * dhdwi / woC.z;

        const glm::dvec3 wi = flipped ? -wiC : wiC;
        const BxDFFlags transmissionFlags = static_cast<BxDFFlags>(BxDFFlags::Glossy | BxDFFlags::Transmission);
        return BSDFSample{wi, f(wo, wi), sampledPdf, transmissionFlags};
    }

    double pdf(const glm::dvec3& wi, const glm::dvec3& wo) const override {
        if (wo.z == 0.0 || wi.z == 0.0) return 0.0;
        const bool flipped = wo.z < 0.0;
        const glm::dvec3 woC = flipped ? -wo : wo;
        const glm::dvec3 wiC = flipped ? -wi : wi;
        const double etaUpper = flipped ? interiorIor : 1.0;
        const double etaLower = flipped ? 1.0 : interiorIor;

        const bool isReflect = wiC.z > 0.0;
        glm::dvec3 hUnnorm = isReflect
            ? (woC + wiC)
            : -(etaUpper * woC + etaLower * wiC);
        if (glm::dot(hUnnorm, hUnnorm) == 0.0) return 0.0;
        glm::dvec3 h = glm::normalize(hUnnorm);
        if (h.z < 0.0) h = -h;

        const double cosThetaWoH = glm::dot(woC, h);
        if (cosThetaWoH <= 0.0) return 0.0;
        const double D = Microfacet::D_GGX(h, alpha);
        const double G1_wo = Microfacet::G1_SmithGGX(woC, alpha);
        const double F = Microfacet::fresnelSchlickDielectric(cosThetaWoH, etaUpper, etaLower);

        if (isReflect) {
            return F * D * G1_wo / (4.0 * woC.z);
        }
        const double cosThetaWiH = glm::dot(wiC, h);
        const double denom = etaUpper * cosThetaWoH + etaLower * cosThetaWiH;
        if (denom == 0.0) return 0.0;
        const double dhdwi = etaLower * etaLower * std::abs(cosThetaWiH) / (denom * denom);
        return (1.0 - F) * D * G1_wo * cosThetaWoH * dhdwi / woC.z;
    }

    BxDFFlags flags() const override {
        return BxDFFlags::GlossyReflectionTransmission;
    }
private:
    glm::dvec3 reflectance;     // kr
    glm::dvec3 transmittance;   // kt
    double interiorIor;         // IOR of the dielectric (1.5 for glass). Exterior = 1.0.
    double alpha;               // GGX roughness; 0 = smooth dielectric, 1 = very rough
};
