#include "object_fps_pvp/present/Surfaces.hpp"

#include "data/JsonFields.hpp"

#include <stdexcept>
#include <utility>

namespace object_fps_pvp::present {

std::optional<SurfaceSettings> ParseSurfaceSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the settings");
        if (data::Integer(data::Member(json, "version"), "version") != 1) throw std::runtime_error("unsupported version");
        data::OnlyMembers(json, {"version", "roughness", "models"}, "the settings");
        SurfaceSettings settings;
        settings.other.roughness = data::Share(data::Member(json, "roughness"), "roughness");
        const auto models = data::Member(json, "models").AsArray();
        if (!models) throw std::runtime_error("models is not an array");
        for (const auto item : models.value()) {
            const auto entry = data::AsObject(item, "a model");
            data::OnlyMembers(entry, {"model", "materials"}, "a model");
            const std::string id = data::String(data::Member(entry, "model"), "model");
            if (id.empty()) throw std::runtime_error("a model's id is empty");
            const auto [model, fresh] = settings.models.try_emplace(id);
            if (!fresh) throw std::runtime_error("the model '" + id + "' is written twice");
            const auto materials = data::Member(entry, "materials").AsArray();
            if (!materials) throw std::runtime_error("materials is not an array");
            for (const auto one : materials.value()) {
                const auto material = data::AsObject(one, "a material");
                data::OnlyMembers(material, {"name", "roughness", "metallic"}, "a material");
                const std::string name = data::String(data::Member(material, "name"), "name");
                if (name.empty()) throw std::runtime_error("a material's name of the model '" + id + "' is empty");
                const Surface surface{data::Share(data::Member(material, "roughness"), "roughness"),
                                      data::Share(data::Member(material, "metallic"), "metallic")};
                if (!model->second.emplace(name, surface).second) {
                    throw std::runtime_error("the material '" + name + "' of the model '" + id + "' is written twice");
                }
            }
        }
        return settings;
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

Surface SurfaceOf(const SurfaceSettings& settings, const std::string_view model, const std::string_view material) {
    const auto found = settings.models.find(model);
    if (found == settings.models.end()) return settings.other;
    const auto surface = found->second.find(material);
    return surface == found->second.end() ? settings.other : surface->second;
}

} // namespace object_fps_pvp::present
