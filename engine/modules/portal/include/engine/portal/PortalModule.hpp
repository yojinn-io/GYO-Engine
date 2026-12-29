#pragma once

// The portal Module: registers Portal in every World it joins, and nothing else (PT-1). It has no System: a step that moves
// a body or fires a shot asks Portal.hpp's functions itself, at the moment that is right for it.

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::Portal {

class PortalModule final : public Orchestration::Module {
public:
    PortalModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::Portal
