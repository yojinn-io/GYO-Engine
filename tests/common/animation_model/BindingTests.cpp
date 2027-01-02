#include "doctest/doctest.h"

#include <limits>
#include <string>
#include <vector>

#include "AnimationModelSupport.hpp"
#include "engine/animation_model/BoneMasks.hpp"
#include "engine/model/Retarget.hpp"

// BuildMasks, Bind and CheckCoverage (animation.zh-Hant.md sections 6 and 7.1-7.2): every BindCode, the clips and
// masks a binding holds, the properties it records as keyed, and the skeleton checks (scene 7).

using namespace GYO::Test::AnimationModel;

namespace {

Pool SmallPool() {
    Pool pool;
    M::Track both = Turning(kSpine, {1.0F, 0.0F, 0.0F}, 0.0F, 30.0F, 1.0F);
    both.translation = Moving(kSpine, {0.0F, 0.2F, 0.0F}, {0.0F, 0.3F, 0.0F}, 1.0F).translation;
    M::Track scaled;
    scaled.node = kHead;
    scaled.scale.times = {0.0F};
    scaled.scale.values = {{1.0F, 2.0F, 1.0F}};
    pool.clips.push_back(Clip("Idle", 1.0F, {both, scaled, Turning(kHandR, {0.0F, 0.0F, 1.0F}, 0.0F, 10.0F, 1.0F)}));
    pool.clips.push_back(Clip("Reload", 1.0F, {Turning(kHandL, {0.0F, 0.0F, 1.0F}, 0.0F, 10.0F, 1.0F)}));
    M::AnimationClip other = Clip("Other", 1.0F, {});
    other.nodeCount = kBoneCount + 1;
    pool.clips.push_back(other);
    return pool;
}

std::string TwoRules(const std::string& mask = "UpperBody", const std::string& second = "Reload") {
    return ProfileText(R"({"name":"act","values":["none","reload"]})", R"({"name":"base","required":true},{"name":"action","mask":")" + mask + R"("})",
                       R"({"id":"base.idle","layer":"base","source":)" + Source("Idle") +
                           R"(},{"id":"action.reload","layer":"action","when":{"act":"reload"},"source":)" + Source(second) + "}");
}

void Refused(const A::CompiledProfile& profile, const AM::MaskWeights& masks, const Pool& pool, const AM::BindCode code,
             const std::string& detail) {
    const auto bound = AM::Bind(profile, Skeleton(), masks, pool.Resolver(), pool.clips);
    REQUIRE_FALSE(bound.has_value());
    CHECK(bound.error().code == code);
    CHECK(bound.error().detail.find(detail) != std::string::npos);
}

} // namespace

TEST_CASE("Bind gives each profile clip its pool index, each mask its weights, and the keyed properties of each node") {
    const Pool pool = SmallPool();
    const A::CompiledProfile profile = Compiled(TwoRules());
    const auto bound = AM::Bind(profile, Skeleton(), Masks(), pool.Resolver(), pool.clips);
    REQUIRE(bound.has_value());
    const AM::SkeletalBinding& binding = *bound;
    CHECK(binding.nodeCount == kBoneCount);
    REQUIRE(binding.clips.size() == profile.clips.size());
    for (std::size_t c = 0; c < profile.clips.size(); ++c) CHECK(pool.clips[binding.clips[c]].name == profile.clips[c].clip);
    REQUIRE(binding.masks.size() == 1);
    CHECK(binding.masks[0] == Masks().masks[0].weights);
    std::size_t idle = 0;
    while (profile.clips[idle].clip != "Idle") ++idle;
    const std::vector<std::uint8_t>& keyed = binding.keyed[idle];
    CHECK(keyed[kSpine] == (AM::kKeyedTranslation | AM::kKeyedRotation));
    CHECK(keyed[kHead] == AM::kKeyedScale);
    CHECK(keyed[kHandR] == AM::kKeyedRotation);
    CHECK(keyed[kRoot] == 0);
    CHECK(keyed[kHandL] == 0);
}

TEST_CASE("Bind marks per layer the nodes where a mask of an override rule begins or changes weight") {
    const Pool pool = SmallPool();
    const auto edgesOf = [&pool](const std::string& layers, const std::string& rules) {
        const auto bound = AM::Bind(Compiled(ProfileText(R"({"name":"act","values":["none","reload"]})", layers, rules)), Skeleton(), Masks(),
                                    pool.Resolver(), pool.clips);
        REQUIRE(bound.has_value());
        return bound->edges;
    };
    const auto marked = [](std::initializer_list<Bone> bones) {
        std::vector<std::uint8_t> edges(kBoneCount, 0);
        for (const Bone bone : bones) edges[bone] = 1;
        return edges;
    };
    const std::string base = R"({"id":"base.idle","layer":"base","source":)" + Source("Idle") + "}";
    const auto act = [](const std::string& id, const std::string& more) {
        return R"(,{"id":"act.)" + id + R"(","layer":"act",)" + more + R"("source":)" + Source("Reload") + "}";
    };
    const std::string reloading = R"("when":{"act":"reload"},)";
    // A layer without a mask has none; the upper body's begins at the spine.
    auto edges = edgesOf(R"({"name":"base","required":true},{"name":"act","mask":"UpperBody"})", base + act("hold", ""));
    REQUIRE(edges.size() == 2);
    CHECK(edges[0].empty());
    CHECK(edges[1] == marked({kSpine}));
    // A soft edge: where the weight changes again. Two rules of two masks: the edges of both.
    edges = edgesOf(R"({"name":"base","required":true},{"name":"act","mask":"SoftUpper"})", base + act("hold", ""));
    CHECK(edges[1] == marked({kSpine, kHead, kHandL, kHandR}));
    edges = edgesOf(R"({"name":"base","required":true},{"name":"act","mask":"UpperBody"})",
                    base + act("hold", "") + act("reload", reloading + R"("mask":"RightSide",)"));
    CHECK(edges[1] == marked({kSpine, kLegR, kHandR}));
    // An additive rule's mask makes none: it has no joints to mix with the layers below.
    edges = edgesOf(R"({"name":"base","required":true},{"name":"act","mask":"UpperBody"})",
                    base + act("hold", "") + act("reload", reloading + R"("mask":"RightSide","blend":"additive","reference":{"same_clip_at":0},)"));
    CHECK(edges[1] == marked({kSpine}));
}

TEST_CASE("BuildMasks builds each mask of a file against the skeleton, or refuses one it does not take with BadMask") {
    AM::BoneMasks file;
    M::MaskSpec upper;
    upper.include = {"spine"};
    upper.exclude = {"hand_l"};
    upper.weights = {{"spine", 0.5F}};
    file.masks.push_back({"UpperBody", upper});
    const auto built = AM::BuildMasks(file, Skeleton());
    REQUIRE(built.has_value());
    REQUIRE(built->masks.size() == 1);
    CHECK(built->masks[0].name == "UpperBody");
    CHECK(built->masks[0].weights == std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 0.5F, 1.0F, 0.0F, 1.0F});
    M::MaskSpec unknown;
    unknown.include = {"tail"};
    file.masks.push_back({"Tail", unknown});
    const auto refused = AM::BuildMasks(file, Skeleton());
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == AM::BindCode::BadMask);
    CHECK(refused.error().detail.find("Tail; UnknownNode") == 0);
}

TEST_CASE("Bind refuses each broken binding with its code (scene 7)") {
    const Pool pool = SmallPool();
    const A::CompiledProfile profile = Compiled(TwoRules());
    SUBCASE("BadMask: weights not one per node, or outside 0..1") {
        AM::MaskWeights masks = Masks();
        masks.masks[0].weights.pop_back();
        Refused(profile, masks, pool, AM::BindCode::BadMask, "UpperBody");
        masks = Masks();
        masks.masks[1].weights[kLegR] = 1.5F;
        Refused(profile, masks, pool, AM::BindCode::BadMask, "RightSide");
        masks.masks[1].weights[kLegR] = -0.1F;
        Refused(profile, masks, pool, AM::BindCode::BadMask, "RightSide");
        masks.masks[1].weights[kLegR] = std::numeric_limits<float>::quiet_NaN();
        Refused(profile, masks, pool, AM::BindCode::BadMask, "RightSide");
    }
    SUBCASE("DuplicateMask") {
        AM::MaskWeights masks = Masks();
        masks.masks.push_back(MaskOf("Legs", {}));
        Refused(profile, masks, pool, AM::BindCode::DuplicateMask, "Legs");
    }
    SUBCASE("UnknownMask") {
        Refused(Compiled(TwoRules("Tail")), Masks(), pool, AM::BindCode::UnknownMask, "Tail");
    }
    SUBCASE("UnknownClip: what the caller's resolver returns") {
        Refused(Compiled(TwoRules("UpperBody", "Missing")), Masks(), pool, AM::BindCode::UnknownClip, "Missing");
    }
    SUBCASE("IncompatibleSkeleton: a clip made for another node count, refused before any sampling") {
        Refused(Compiled(TwoRules("UpperBody", "Other")), Masks(), pool, AM::BindCode::IncompatibleSkeleton, "Other: 9 nodes");
    }
}

TEST_CASE("CheckCoverage takes a skeleton whose every node is bound or declared unanimated, and names the others (scene 7)") {
    const std::vector<M::Node> body = Skeleton();
    std::vector<M::Node> library = Skeleton();
    library.pop_back();  // the library has no hand_r
    library.erase(library.begin() + kHandL);
    const auto bound = M::BindByName(library, body);
    REQUIRE(bound.has_value());
    const M::NameBinding& binding = *bound;
    const std::vector<std::string> none;
    const auto refused = AM::CheckCoverage(binding, body, none);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == AM::BindCode::IncompatibleSkeleton);
    CHECK(refused.error().detail == "hand_l hand_r");
    const std::vector<std::string> one{"hand_r"};
    const auto still = AM::CheckCoverage(binding, body, one);
    REQUIRE_FALSE(still.has_value());
    CHECK(still.error().detail == "hand_l");
    const std::vector<std::string> both{"hand_r", "hand_l"};
    CHECK(AM::CheckCoverage(binding, body, both).has_value());
    const auto whole = M::BindByName(body, body);
    REQUIRE(whole.has_value());
    CHECK(AM::CheckCoverage(*whole, body, none).has_value());
}
