#include "engine/portal/PortalModule.hpp"

#include "engine/kernel/Registry.hpp"
#include "engine/portal/Portal.hpp"

namespace GYO::Engine::Portal {

void PortalModule::Build(Orchestration::WorldSetup& setup) { setup.Registrar().Component<Portal>({.name = "Portal"}); }

} // namespace GYO::Engine::Portal
