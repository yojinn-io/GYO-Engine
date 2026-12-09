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
    std::optional<std::string> catalog;
};

struct RegistrationPlan final {
    std::size_t catalog{};              // index into content.manifest.catalogs
    std::optional<std::size_t> entry;   // the entry updated in that catalog; none: a new entry at its end
    std::optional<std::string> previousPath; // an updated entry's old path, when it changes
};

// Where the request goes in content. InvalidRegistration when the id is not one a catalog takes, the type is empty,
// the path is not a relative content path or is content.json, the id is registered with another type, the path is
// registered under another id in any catalog, the named catalog is not listed or is not the one that has the id, or
// content.json lists no catalog.
[[nodiscard]] Result<RegistrationPlan> PlanRegistration(const GYO::Engine::Asset::Content& content,
                                                        const RegistrationRequest& request);

// The catalog after the plan, as data: the entry appended, or the updated entry with the new path.
[[nodiscard]] GYO::Engine::Asset::Catalog PlannedCatalog(const GYO::Engine::Asset::Catalog& catalog,
                                                         const RegistrationPlan& plan,
                                                         const RegistrationRequest& request);

// The catalog text after the plan (the plan made for this text's catalog). An update replaces only the path value of
// that entry; a new entry follows the last one on a line of its own with its indentation, or opens an empty array.
// The result is read again and must be PlannedCatalog of what the text read as. InvalidCatalog when the text is not a
// catalog asset reads, or the entry cannot be located in it; InvalidRegistration when a value cannot be written as
// JSON.
[[nodiscard]] Result<std::string> EditCatalogText(std::string_view text, const RegistrationPlan& plan,
                                                  const RegistrationRequest& request);

} // namespace audio_editor
