#pragma once

#include "asset_builder/Error.hpp"
#include "asset_builder/Registration.hpp"

#include "engine/asset/Catalog.hpp"

#include <span>
#include <string>
#include <vector>

// Registrations added to a content root's catalogs and taken out of them, as the texts the catalogs then have. It
// writes no file: import, build and the editor each write theirs in their own order.
namespace asset_builder {

struct CatalogEdit final {
    std::string contentPath; // the catalog, as content.json lists it
    std::string text;        // its whole text after the edit
};

struct CatalogPlan final {
    std::vector<RegistrationPlan> registrations; // one per request, in order
    std::vector<CatalogEdit> edits;              // the catalogs whose text changes, each once
    GYO::Engine::Asset::Content planned;         // the content as it must read after the edits
};

// The entries of the ids in removals taken out first (a request may then register an id or a path one of them had; an
// id nothing is registered under is nothing to take out), each request in order planned against what is left and the
// requests before it made (PlanRegistration: a request that moves an entry frees its old path for the ones after it),
// then each catalog that changes written whole in asset's Lines layout; a catalog left as it is has no edit. The
// requests may go to more than one catalog. PlanRegistration's errors; InvalidCatalog when asset does not write the
// planned catalog.
//
// An id decides alone, whoever registered it. A caller that only adds what is new refuses the plan when a registration
// has a previousPath: the id was someone else's (an update without one is its own entry, already there). A caller that
// takes out only what it added compares the entry's type and path first. One refused request refuses them all; a
// caller that wants the others plans them one at a time, each on the planned content of the one before. Taking out what
// was added gives the bytes back when the catalog was in the Lines layout with LF.
[[nodiscard]] Result<CatalogPlan> PlanCatalogEdits(const GYO::Engine::Asset::Content& content,
                                                   std::span<const RegistrationRequest> requests,
                                                   std::span<const std::string> removals = {});

} // namespace asset_builder
