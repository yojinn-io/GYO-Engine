#pragma once

#include "audio_editor/Error.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

// Registering one asset in a content root. The catalog's format and rules are asset's (engine/asset/Catalog.hpp);
// where an entry goes and what is refused is the editor's policy, and the text is edited so that every byte other
// than that entry stays as the author wrote it.
namespace audio_editor {

struct RegistrationRequest final {
    std::string id;
    std::string type;
    std::string path; // a relative content path
    // The catalog a new id goes to, as content.json lists it; none: the first one listed. An id already registered
    // stays in its catalog, and naming another one is refused.
    std::optional<std::string> catalog{};
};

struct RegistrationPlan final {
    std::size_t catalog{};                     // index into content.manifest.catalogs
    bool update{};                             // the id is in that catalog; false: a new entry at its end
    std::optional<std::string> previousPath{}; // an updated entry's old path, when it changes
};

// Where the request goes in content. InvalidRegistration when the id is not one a catalog takes, the type is empty,
// the path is not a relative content path or is content.json, the id is registered with another type, the path is
// registered under another id in any catalog, the named catalog is not listed or is not the one that has the id, or
// content.json lists no catalog.
[[nodiscard]] Result<RegistrationPlan> PlanRegistration(const GYO::Engine::Asset::Content& content,
                                                        const RegistrationRequest& request);

// The catalog after the request, as data: the entry with the request's id given the new path, or the entry appended
// when the catalog has no such id.
[[nodiscard]] GYO::Engine::Asset::Catalog PlannedCatalog(const GYO::Engine::Asset::Catalog& catalog,
                                                         const RegistrationRequest& request);

// The catalog text after the request. The entry with the request's id gets only its path value replaced (a text
// whose entry already has that path comes back as it is); without one, a new entry follows the last one on a line of
// its own, with its indentation and line ending, or opens an empty array. The result is read again and must be
// PlannedCatalog of what the text read as. InvalidCatalog when the text is not a catalog asset reads, or the entry or
// the assets array cannot be located in it; InvalidRegistration when a value cannot be written as JSON.
[[nodiscard]] Result<std::string> EditCatalogText(std::string_view text, const RegistrationRequest& request);

} // namespace audio_editor
