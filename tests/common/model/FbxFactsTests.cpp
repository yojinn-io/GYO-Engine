#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <vector>

#include "engine/model/FbxFacts.hpp"

// What an FBX file says of itself besides its model (model.zh-Hant.md section
// 3.1): on the contract example, and on a file written here that has what the
// example has not.

using namespace GYO::Engine;
using Model::FbxFacts;
using Model::FbxLoaderCode;
using Model::ReadFbxFacts;

namespace {

std::string Bar() {
    std::ifstream in(std::filesystem::path(GYO_MODEL_CONTRACT_DIR) / "skinned_bar.fbx", std::ios::binary);
    REQUIRE(in.good());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

auto Read(const std::string& file) { return ReadFbxFacts(std::as_bytes(std::span(file))); }

// Two materials: Plain with no picture, Painted with two. One of the two and a
// picture of no material are in the file. content: what stands for their bytes;
// keys: of a curve that belongs to no clip.
std::string Written(const std::string& content, const std::string& keys) {
    return R"(; FBX 7.4.0 project file
FBXHeaderExtension:  {
	FBXHeaderVersion: 1003
	FBXVersion: 7400
}
Objects:  {
	Material: 10, "Material::Plain", "" {
		Version: 102
		ShadingModel: "phong"
	}
	Material: 11, "Material::Painted", "" {
		Version: 102
		ShadingModel: "phong"
	}
	Texture: 20, "Texture::Color", "" {
		Type: "TextureVideoClip"
		FileName: "C:\art\color.png"
		RelativeFilename: "textures\color.png"
	}
	Texture: 21, "Texture::Bumps", "" {
		Type: "TextureVideoClip"
		FileName: "bumps.jpg"
		RelativeFilename: ""
	}
	Video: 30, "Video::Color", "Clip" {
		Type: "Clip"
		FileName: "C:\art\color.png"
		RelativeFilename: "textures\color.png"
)" + content + R"(	}
	Video: 31, "Video::Loose", "Clip" {
		Type: "Clip"
		FileName: "loose.png"
		RelativeFilename: "loose.png"
)" + content + R"(	}
	Video: 32, "Video::Bumps", "Clip" {
		Type: "Clip"
		FileName: "bumps.jpg"
		RelativeFilename: ""
	}
	AnimationCurve: 40, "AnimCurve::", "" {
		Default: 0
		KeyVer: 4008
)" + keys + R"(	}
}
Connections:  {
	C: "OP",20,11, "DiffuseColor"
	C: "OP",21,11, "NormalMap"
	C: "OO",30,20
	C: "OO",32,21
}
)";
}

const std::string kContent = "\t\tContent: , \"iVBORw0KGgo=\"\n";
const std::string kKeys = R"(		KeyTime: *2 {
			a: 0,46186158000
		}
		KeyValueFloat: *2 {
			a: 0,1
		}
		KeyAttrFlags: *1 {
			a: 24840
		}
		KeyAttrDataFloat: *4 {
			a: 0,0,0,0
		}
		KeyAttrRefCount: *1 {
			a: 2
		}
)";

// A curve that is there, and has none.
const std::string kNoKeys = [] {
    std::string text;
    for (const char* const name : {"KeyTime", "KeyValueFloat", "KeyAttrFlags", "KeyAttrDataFloat", "KeyAttrRefCount"}) text += std::string("\t\t") + name + ": *0 {\n\t\t\ta: \n\t\t}\n";
    return text;
}();

std::vector<std::string> Sorted(std::vector<std::string> names) {
    std::ranges::sort(names);
    return names;
}

} // namespace

TEST_CASE("ReadFbxFacts of the contract example: one picture, none in the file, clips") {
    const auto facts = Read(Bar());
    REQUIRE(facts.has_value());
    // Paint, and two with none (FbxLoaderTests).
    REQUIRE(facts->pictures.size() == 3);
    std::vector<Model::FbxPicture> all;
    for (const auto& ofOne : facts->pictures) all.insert(all.end(), ofOne.begin(), ofOne.end());
    REQUIRE(all.size() == 1);
    CHECK(all[0].property == "DiffuseColor");
    CHECK(all[0].path == "textures/paint.png");
    CHECK(facts->embedded.empty());
    CHECK(facts->isAnimated);
}

TEST_CASE("ReadFbxFacts gives every picture of each material, those the loader leaves out too") {
    const auto facts = Read(Written(kContent, kKeys));
    REQUIRE(facts.has_value());
    REQUIRE(facts->pictures.size() == 2);
    CHECK_MESSAGE(facts->pictures[0].empty(), "[mf-facts-order] in the order of the materials");
    std::vector<std::string> painted;
    for (const Model::FbxPicture& one : facts->pictures[1]) painted.push_back(one.property + " " + one.path + (one.isBaseColor ? " base" : ""));
    // The separator is '/', whatever the file has; its FileName where it gives no relative one.
    CHECK_MESSAGE((Sorted(painted) == std::vector<std::string>{"DiffuseColor textures/color.png base", "NormalMap bumps.jpg"}), "[mf-facts-pictures]");
}

TEST_CASE("ReadFbxFacts names the pictures whose bytes are in the file") {
    const auto with = Read(Written(kContent, kKeys));
    REQUIRE(with.has_value());
    CHECK_MESSAGE((Sorted(with->embedded) == std::vector<std::string>{"loose.png", "textures/color.png"}), "[mf-facts-embedded] of no material too");
    const auto without = Read(Written("", kKeys));
    REQUIRE(without.has_value());
    CHECK_MESSAGE(without->embedded.empty(), "[mf-facts-embedded] a file that only names them");
    CHECK(without->pictures[1].size() == 2);
}

TEST_CASE("ReadFbxFacts tells keys that belong to no clip") {
    const auto keyed = Read(Written("", kKeys));
    REQUIRE(keyed.has_value());
    CHECK_MESSAGE(keyed->isAnimated, "[mf-facts-animated]");
    const auto still = Read(Written("", kNoKeys));
    REQUIRE(still.has_value());
    CHECK_MESSAGE(!still->isAnimated, "[mf-facts-animated] a curve without a key");
}

TEST_CASE("ReadFbxFacts refuses what FbxLoader refuses") {
    const auto text = Read("hello, this is not a model");
    REQUIRE_FALSE(text.has_value());
    CHECK(text.error().code == FbxLoaderCode::NotFbx);
    const std::string bar = Bar();
    const auto half = Read(bar.substr(0, bar.size() / 2));
    REQUIRE_FALSE(half.has_value());
    CHECK(half.error().code == FbxLoaderCode::Undecodable);
}
