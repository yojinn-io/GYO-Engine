#include "model_viewer/Models.hpp"

#include "model_viewer/Files.hpp"

#include <algorithm>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace Model = GYO::Engine::Model;

Error InvalidDocument(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

} // namespace

ModelCache::Entry ModelCache::Get(const std::string& path) {
    if (const auto found = loaded_.find(path); found != loaded_.end()) return {.model = found->second, .problem = {}};
    return Reload(path);
}

ModelCache::Entry ModelCache::Reload(const std::string& path) {
    auto model = LoadModel(path);
    if (!model) {
        loaded_.erase(path);
        return {.model = nullptr, .problem = Base::Describe(model.error())};
    }
    auto shared = std::make_shared<const Model::ModelData>(std::move(model).value());
    loaded_.insert_or_assign(path, shared);
    return {.model = std::move(shared), .problem = {}};
}

Result<void> CheckClipAgainstModel(const ClipEvents& clip, const Model::ModelData& model, const std::string& where) {
    const auto index = model.FindClip(clip.clip);
    if (!index) return Base::Err(InvalidDocument("the model has no clip " + clip.clip, where + ".clip"));
    const double duration = model.clips[*index].duration;
    for (std::size_t e = 0; e < clip.events.size(); ++e) {
        if (clip.events[e].seconds > duration) {
            return Base::Err(InvalidDocument("after the clip's end", where + ".events[" + std::to_string(e) + "].seconds"));
        }
    }
    return {};
}

Result<void> CheckAgainstModels(const ModelEvents& events, ModelCache& models, const std::vector<std::string>& unread) {
    for (std::size_t c = 0; c < events.clips.size(); ++c) {
        const ClipEvents& clip = events.clips[c];
        if (std::find(unread.begin(), unread.end(), clip.model) != unread.end()) continue;
        const ModelCache::Entry entry = models.Get(clip.model);
        if (!entry.model) continue;
        if (auto checked = CheckClipAgainstModel(clip, *entry.model, "clips[" + std::to_string(c) + "]"); !checked) {
            return checked;
        }
    }
    return {};
}

} // namespace model_viewer
