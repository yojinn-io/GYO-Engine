#pragma once

#include <cstdint>
#include <cstring>
#include <regex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The bytes of raw material, made here: sounds, pictures, and a model with a picture.
namespace editor_tests {

inline void Put(std::string& text, const std::uint32_t value, const int bytes) {
    for (int index = 0; index < bytes; ++index) text += static_cast<char>((value >> (8 * index)) & 0xFFU);
}

// A WAV of frames of a sound that goes up and down; tag 1: whole numbers, 3: float.
inline std::string Wav(const std::uint32_t rate, const std::uint16_t channels, const std::uint16_t bits, const std::uint32_t frames, const std::uint16_t tag = 1) {
    std::string data;
    for (std::uint32_t at = 0; at < frames * channels; ++at) {
        const double value = static_cast<double>(at % 64) / 64.0 - 0.5;
        if (tag == 3) {
            const auto single = static_cast<float>(value);
            std::uint32_t written = 0;
            std::memcpy(&written, &single, sizeof written);
            Put(data, written, 4);
        } else if (bits == 8) {
            Put(data, static_cast<std::uint32_t>(128 + static_cast<int>(value * 127)), 1);
        } else {
            Put(data, static_cast<std::uint32_t>(static_cast<std::int32_t>(value * static_cast<double>((std::int64_t{1} << (bits - 1)) - 1))), bits / 8);
        }
    }
    std::string wav = "RIFF";
    Put(wav, static_cast<std::uint32_t>(36 + data.size()), 4);
    wav += "WAVEfmt ";
    Put(wav, 16, 4);
    Put(wav, tag, 2);
    Put(wav, channels, 2);
    Put(wav, rate, 4);
    Put(wav, rate * channels * bits / 8, 4);
    Put(wav, static_cast<std::uint32_t>(channels * bits / 8), 2);
    Put(wav, bits, 2);
    wav += "data";
    Put(wav, static_cast<std::uint32_t>(data.size()), 4);
    return wav + data;
}

inline std::uint32_t Crc(const std::string_view text) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (const char one : text) {
        crc ^= static_cast<unsigned char>(one);
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1U) ^ ((crc & 1U) != 0 ? 0xEDB88320U : 0U);
    }
    return ~crc;
}

inline void PutBig(std::string& text, const std::uint32_t value) {
    for (int index = 3; index >= 0; --index) text += static_cast<char>((value >> (8 * index)) & 0xFFU);
}

inline std::string Chunk(const std::string& name, const std::string& data) {
    std::string chunk;
    PutBig(chunk, static_cast<std::uint32_t>(data.size()));
    chunk += name + data;
    PutBig(chunk, Crc(name + data));
    return chunk;
}

// A grey picture of one shade; extra: chunks before its end.
inline std::string Png(const std::uint32_t width, const std::uint32_t height, const char shade, const std::string& extra = {}) {
    std::string rows;
    for (std::uint32_t row = 0; row < height; ++row) rows += '\0' + std::string(width, shade);
    std::uint32_t low = 1;
    std::uint32_t high = 0;
    for (const char one : rows) {
        low = (low + static_cast<unsigned char>(one)) % 65521U;
        high = (high + low) % 65521U;
    }
    std::string stream = "\x78\x01\x01"; // one block, not compressed
    Put(stream, static_cast<std::uint32_t>(rows.size()), 2);
    Put(stream, ~static_cast<std::uint32_t>(rows.size()), 2);
    stream += rows;
    PutBig(stream, high << 16U | low);
    std::string header;
    PutBig(header, width);
    PutBig(header, height);
    header += std::string("\x08\x00\x00\x00\x00", 5);
    return "\x89PNG\r\n\x1A\n" + Chunk("IHDR", header) + extra + Chunk("IDAT", stream) + Chunk("IEND", {});
}

// One face in metres, 2 high and 1 wide, whose material has that picture; the picture's path is as seen from the model's folder.
inline std::string Fbx(const std::string& picture) {
    return R"(; FBX 7.4.0 project file
FBXHeaderExtension:  {
	FBXHeaderVersion: 1003
	FBXVersion: 7400
}
GlobalSettings:  {
	Version: 1000
	Properties70:  {
		P: "UpAxis", "int", "Integer", "",1
		P: "UpAxisSign", "int", "Integer", "",1
		P: "FrontAxis", "int", "Integer", "",2
		P: "FrontAxisSign", "int", "Integer", "",1
		P: "CoordAxis", "int", "Integer", "",0
		P: "CoordAxisSign", "int", "Integer", "",1
		P: "UnitScaleFactor", "double", "Number", "",100
	}
}
Objects:  {
	Geometry: 1, "Geometry::Face", "Mesh" {
		Vertices: *9 {
			a: 0,0,0,1,0,0,0,2,0
		}
		PolygonVertexIndex: *3 {
			a: 0,1,-3
		}
		GeometryVersion: 124
	}
	Model: 2, "Model::Face", "Mesh" {
		Version: 232
	}
	Material: 3, "Material::Paint", "" {
		Version: 102
		ShadingModel: "phong"
	}
	Texture: 4, "Texture::Sheet", "" {
		Type: "TextureVideoClip"
		Version: 202
		FileName: ")" + picture + R"("
		RelativeFilename: ")" + picture + R"("
	}
}
Connections:  {
	C: "OO",2,0
	C: "OO",1,2
	C: "OO",3,2
	C: "OP",4,3, "DiffuseColor"
}
)";
}

// A clip that moves one node a metre to the right for each second; the node has nothing to be seen on it.
inline std::string FbxClip(const std::string& name, const std::string& node, const int seconds) {
    const std::string end = std::to_string(std::int64_t{46186158000} * seconds);
    std::string curves;
    std::string links;
    for (int axis = 0; axis < 3; ++axis) {
        const std::string id = std::to_string(13 + axis);
        curves += "\tAnimationCurve: " + id + R"(, "AnimCurve::", "" {
		Default: 0
		KeyVer: 4008
		KeyTime: *2 { a: 0,)" + end + R"( }
		KeyValueFloat: *2 { a: 0,)" + std::to_string(axis == 0 ? seconds : 0) + R"( }
		KeyAttrFlags: *1 { a: 4 }
		KeyAttrDataFloat: *4 { a: 0,0,0,0 }
		KeyAttrRefCount: *1 { a: 2 }
	}
)";
        links += "\tC: \"OP\"," + id + ",12, \"d|" + std::string(1, static_cast<char>('X' + axis)) + "\"\n";
    }
    const std::string model = Fbx("");
    return model.substr(0, model.find("Objects:")) + R"(Objects:  {
	Model: 2, "Model::)" + node + R"(", "Null" {
		Version: 232
	}
	AnimationStack: 10, "AnimStack::)" + name + R"(", "" {
		Properties70:  {
			P: "LocalStart", "KTime", "Time", "",0
			P: "LocalStop", "KTime", "Time", "",)" + end + R"(
		}
	}
	AnimationLayer: 11, "AnimLayer::Base", "" {
	}
	AnimationCurveNode: 12, "AnimCurveNode::T", "" {
	}
)" + curves + R"(}
Connections:  {
	C: "OO",2,0
	C: "OO",11,10
	C: "OO",12,11
	C: "OP",12,2, "Lcl Translation"
)" + links + "}\n";
}

// A file with the clips of two, which move one node.
inline std::string FbxOfTwoClips(std::string first, const std::string& second) {
    const std::string other = std::regex_replace(second, std::regex(R"(\b1([0-5])\b)"), "2$1"); // numbers of their own
    const std::size_t clip = other.find("\tAnimationStack");
    first.insert(first.find("}\nConnections:"), other.substr(clip, other.find("}\nConnections:") - clip));
    return first.replace(first.rfind("}\n"), 2, other.substr(other.find("\tC: \"OO\",21,20")));
}

// Two such faces, each with its own picture.
inline std::string FbxOfTwo(const std::string& picture, const std::string& other) {
    const std::string first = Fbx(picture);
    const auto within = [](const std::string& text, const std::string& name) {
        const std::size_t begin = text.find(name + ":  {\n") + name.size() + 4;
        return text.substr(begin, text.find("\n}\n", begin) + 1 - begin);
    };
    // The other's have numbers and names of their own.
    std::string objects = std::regex_replace(within(Fbx(other), "Objects"), std::regex(R"((Geometry|Model|Material|Texture): (\d))"), "$1: 1$2");
    objects = std::regex_replace(objects, std::regex("::"), "::Other");
    const std::string connections = std::regex_replace(within(first, "Connections"), std::regex(",([1-4])"), ",1$1");
    return first.substr(0, first.find("Objects:")) + "Objects:  {" + within(first, "Objects") + objects.substr(1) + "}\nConnections:  {" + within(first, "Connections") + connections.substr(1) + "}\n";
}

inline std::string Swapped(std::string text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    return at == std::string::npos ? "there is none of: " + from : text.replace(at, from.size(), to);
}

// The example's description with a kind of models that are brought in, each set's with its pictures and clips, and one
// that has a set of its own there.
inline std::string WithBeasts(const std::string& description) {
    return Swapped(description, R"({"name": "noise")", R"({"name": "pet_model", "label": {"ja": "ペット", "en": "Pet"}, "holds": "model", "new": false,
       "path": "beasts/pet/models/{file}", "id": "example.model.pet.{name}"},
      {"name": "beast_model", "label": {"ja": "けもの", "en": "Beast"}, "holds": "model", "owner": {"ja": "まとまり", "en": "Set"},
       "path": "beasts/{owner}/models/{file}", "id": "example.model.beast.{owner}",
       "pictures": {"path": "beasts/{owner}/pictures/{file}", "id": "example.picture.beast.{owner}.{name}"},
       "unscaled": true, "front": true, "ground_metres": 0.001},
      {"name": "beast_clip", "label": {"ja": "けものの動き", "en": "Beast animation"}, "holds": "clips", "owner": {"ja": "まとまり", "en": "Set"},
       "path": "beasts/{owner}/clips/{file}", "id": "example.clip.beast.{owner}.{name}", "private": true, "moves": ["beast_model"]},
      {"name": "noise")");
}

// A file as the binary ones are, of texts alone: each in a node of that name, which is in another.
inline std::string BinaryFbx(const std::uint32_t version, const std::vector<std::pair<std::string, std::string>>& texts) {
    const int wide = version >= 7500 ? 8 : 4;
    std::string file("Kaydara FBX Binary  \0\x1A\0", 23);
    Put(file, version, 4);
    const auto length = [&](std::string& to, const std::size_t value) {
        Put(to, static_cast<std::uint32_t>(value), 4);
        if (wide == 8) Put(to, 0, 4);
    };
    const std::string last(static_cast<std::size_t>(3 * wide + 1), '\0');
    const auto node = [&](const std::size_t at, const std::string& name, const std::uint32_t count, const std::string& values, const std::string& within) {
        std::string one;
        length(one, at + static_cast<std::size_t>(3 * wide + 1) + name.size() + values.size() + within.size());
        length(one, count);
        length(one, values.size());
        return one + static_cast<char>(name.size()) + name + values + within;
    };
    const std::size_t outer = file.size();
    std::string within;
    for (const auto& [name, text] : texts) {
        // Beside it a number, a list as it is and one that is packed: what is to be gone past.
        std::string values = "I";
        Put(values, 7, 4);
        values += 'd';
        for (const std::uint32_t number : {1U, 0U, 8U}) Put(values, number, 4);
        values += std::string(8, 'S') + 'i';
        for (const std::uint32_t number : {100U, 1U, 3U}) Put(values, number, 4);
        values += "SSSS";
        Put(values, static_cast<std::uint32_t>(text.size()), 4);
        within += node(outer + static_cast<std::size_t>(3 * wide + 1) + 7 + within.size(), name, 4, values + text, {});
    }
    return file + node(outer, "Objects", 0, {}, within + last) + last + "the end";
}

} // namespace editor_tests
