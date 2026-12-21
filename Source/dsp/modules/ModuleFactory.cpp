#include "../Modules.h"

namespace physika
{
std::unique_ptr<Module> createModule (int m)
{
    switch (m)
    {
        case Doppler:      return std::make_unique<DopplerModule>();
        case Helmholtz:    return std::make_unique<HelmholtzModule>();
        case Larsen:       return std::make_unique<LarsenModule>();
        case Interference: return std::make_unique<InterferenceModule>();
        case Dispersion:   return std::make_unique<DispersionModule>();
        case Diffraction:  return std::make_unique<DiffractionModule>();
        case Refraction:   return std::make_unique<RefractionModule>();
        case Beating:      return std::make_unique<BeatingModule>();
        case Absorption:   return std::make_unique<AbsorptionModule>();
        case Diffusion:    return std::make_unique<DiffusionModule>();
        case Shockwave:    return std::make_unique<ShockwaveModule>();
        case Cavitation:   return std::make_unique<CavitationModule>();
        default:           return nullptr;
    }
}
} // namespace physika
