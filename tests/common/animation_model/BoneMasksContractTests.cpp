#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <deque>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "engine/animation_model/BoneMasks.hpp"
#include "engine/animation_model/BoneMasksLoader.hpp"
#include "engine/asset/AssetStore.hpp"

// The gyo.bone_masks Data Contract, version 1 (animation.zh-Hant.md section 6): reading the example in contract/,
// every refusal of the file's shape, and the loader through the asset store.

using namespace GYO::Engine;
using AnimationModel::BoneMasksFileCode;

namespace {

std::string ReadExample(const std::string& name) {
    std::ifstream in(std::string(GYO_BONE_MASKS_CONTRACT_DIR) + "/" + name, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::string File(const std::string& masks) { return R"({"schema":"gyo.bone_masks","version":1,"masks":[)" + masks + "]}"; }

void Refused(const std::string& text, const BoneMasksFileCode code, const std::string& pointer) {
    const auto read = AnimationModel::ParseBoneMasks(text);
    INFO(text);
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().code == code);
    CHECK(read.error().detail.find(pointer) == 0);
}

class InlineExecutor final : public Asset::AssetExecutor {
public:
    void Submit(Job job) override {
        queue_.push_back(std::move(job));
        if (running_) return;
        running_ = true;
        while (!queue_.empty()) {
            Job next = std::move(queue_.front());
            queue_.pop_front();
            next();
        }
        running_ = false;
    }

private:
    std::deque<Job> queue_;
    bool running_ = false;
};

} // namespace

TEST_CASE("Bone masks contract reads the example with every field, in the file's order") {
    const auto read = AnimationModel::ParseBoneMasks(ReadExample("masks.json"));
    REQUIRE(read.has_value());
    const std::vector<AnimationModel::NamedMask>& masks = read->masks;
    REQUIRE(masks.size() == 3);
    CHECK(masks[0].name == "UpperBody");
    CHECK(masks[0].spec.include == std::vector<std::string>{"spine"});
    CHECK(masks[0].spec.exclude.empty());
    CHECK(masks[0].spec.weights.empty());
    CHECK(masks[1].name == "RightHand");
    CHECK(masks[2].name == "SoftUpper");
    CHECK(masks[2].spec.exclude == std::vector<std::string>{"hand_l"});
    REQUIRE(masks[2].spec.weights.size() == 1);
    CHECK(masks[2].spec.weights[0].first == "spine");
    CHECK(masks[2].spec.weights[0].second == 0.5F);
    // An empty list is a file with no masks.
    const auto empty = AnimationModel::ParseBoneMasks(File(""));
    REQUIRE(empty.has_value());
    CHECK(empty->masks.empty());
}

TEST_CASE("Bone masks contract refuses each broken shape with its code and the field's JSON pointer") {
    Refused("{", BoneMasksFileCode::BadJson, "");
    Refused(R"({"schema":"gyo.animation_profile","version":1,"masks":[]})", BoneMasksFileCode::BadVersion, "/schema");
    Refused(R"({"schema":"gyo.bone_masks","version":2,"masks":[]})", BoneMasksFileCode::BadVersion, "/version");
    Refused(R"({"schema":"gyo.bone_masks","version":1})", BoneMasksFileCode::BadField, "/masks");
    Refused(R"({"schema":"gyo.bone_masks","version":1,"masks":[],"extra":1})", BoneMasksFileCode::BadField, "/extra");
    Refused(R"({"schema":"gyo.bone_masks","version":1,"masks":{}})", BoneMasksFileCode::BadField, "/masks");
    Refused(File("1"), BoneMasksFileCode::BadField, "/masks/0");
    Refused(File(R"({"include":["spine"]})"), BoneMasksFileCode::BadField, "/masks/0/name");
    Refused(File(R"({"name":""})"), BoneMasksFileCode::BadField, "/masks/0/name");
    Refused(File(R"({"name":"A","shape":1})"), BoneMasksFileCode::BadField, "/masks/0/shape");
    Refused(File(R"({"name":"A","include":"spine"})"), BoneMasksFileCode::BadField, "/masks/0/include");
    Refused(File(R"({"name":"A","include":[""]})"), BoneMasksFileCode::BadField, "/masks/0/include/0");
    Refused(File(R"({"name":"A","exclude":[3]})"), BoneMasksFileCode::BadField, "/masks/0/exclude/0");
    Refused(File(R"({"name":"A","weights":{}})"), BoneMasksFileCode::BadField, "/masks/0/weights");
    Refused(File(R"({"name":"A","weights":[{"node":"spine"}]})"), BoneMasksFileCode::BadField, "/masks/0/weights/0/weight");
    Refused(File(R"({"name":"A","weights":[{"node":"spine","weight":-1e39}]})"), BoneMasksFileCode::BadField,
            "/masks/0/weights/0/weight");
    Refused(File(R"({"name":"A","weights":[{"weight":1}]})"), BoneMasksFileCode::BadField, "/masks/0/weights/0/node");
    Refused(File(R"({"name":"A","weights":[{"node":"spine","weight":"half"}]})"), BoneMasksFileCode::BadField,
            "/masks/0/weights/0/weight");
    Refused(File(R"({"name":"A","weights":[{"node":"spine","weight":1,"x":0}]})"), BoneMasksFileCode::BadField,
            "/masks/0/weights/0/x");
}

TEST_CASE("Bone masks loader through the asset store: the example loads, a broken file fails with its code") {
    InlineExecutor executor;
    Asset::AssetStoreOptions options;
    options.contentRoot = GYO_BONE_MASKS_CONTRACT_DIR;
    Asset::CatalogEntry masks;
    masks.id = Asset::AssetId("game.masks");
    masks.type = "bone_masks";
    masks.path = "masks.json";
    Asset::CatalogEntry broken = masks;
    broken.id = Asset::AssetId("game.broken");
    broken.path = "broken.json";
    const std::vector<Asset::CatalogEntry> entries{masks, broken};
    Asset::AssetStore store(entries, options, &executor);
    REQUIRE(store.Loaders().Register<AnimationModel::BoneMasksLoader>().has_value());
    const auto loaded = store.Read(store.Request<AnimationModel::BoneMasks>(Asset::AssetId("game.masks")));
    REQUIRE(loaded != nullptr);
    CHECK(loaded->masks.size() == 3);
    CHECK(store.Read(store.Request<AnimationModel::BoneMasks>(Asset::AssetId("game.broken"))) == nullptr);
    const Asset::AssetSnapshot snapshot = store.Snapshot();
    const Asset::AssetRecord* const record = snapshot.Find(Asset::AssetId("game.broken"));
    REQUIRE(record != nullptr);
    REQUIRE(record->failure.has_value());
    CHECK(record->failure->code == Asset::AssetLoadFailureCode::LoaderFailed);
    CHECK(record->failure->detail.find("BadVersion") != std::string::npos);
    CHECK(record->failure->detail.find("game.broken") != std::string::npos);
}
