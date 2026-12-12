#pragma once

#include "model_viewer/Error.hpp"
#include "model_viewer/ModelEvents.hpp"

#include "engine/model/ModelData.hpp"

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>

// The models a document names, and the rules the document keeps against them.
namespace model_viewer {

// Each model loaded by its content path, from its file under the content root (FileOf, LoadModel). One that loads is
// kept until Reload; one that does not is tried again at the next Get (the author may put it right meanwhile), so its
// failure is never stale.
class ModelCache final {
public:
    explicit ModelCache(std::string contentRoot = {}) : contentRoot_(std::move(contentRoot)) {}

    struct Entry final {
        std::shared_ptr<const GYO::Engine::Model::ModelData> model; // null when it did not load
        std::string problem;                                         // why, when it did not
    };
    [[nodiscard]] Entry Get(const std::string& path);
    // Reads the file again (the author opened it anew: it may have been exported again).
    [[nodiscard]] Entry Reload(const std::string& path);

private:
    std::string contentRoot_;
    std::map<std::string, std::shared_ptr<const GYO::Engine::Model::ModelData>, std::less<>> loaded_;
};

// The rules a clip's entry keeps against its model: the clip is one of the model's, and each event is within the
// clip's duration. InvalidDocument at where (clips[<index>]) or a member under it.
[[nodiscard]] Result<void> CheckClipAgainstModel(const ClipEvents& clip, const GYO::Engine::Model::ModelData& model,
                                                 const std::string& where);

// CheckClipAgainstModel for each clip whose model loads; the first that breaks it. A model that does not load is not
// a reason to refuse (the document may be saved before its files are in place). The document's paths are content
// paths (the Viewer's form).
[[nodiscard]] Result<void> CheckAgainstModels(const ModelEvents& events, ModelCache& models);

} // namespace model_viewer
