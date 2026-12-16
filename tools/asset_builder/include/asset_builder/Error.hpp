#pragma once

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

#include <cstdint>

// AssetBuilder's Runtime Error. Codes exist only for distinctions a caller branches on or a test asserts; the cause
// from an engine module is kept in the detail (Base::CauseDetail).
namespace asset_builder {

enum class ErrorCode : std::uint8_t {
    ReadFailed = 1,      // a file could not be read
    WriteFailed,         // a file could not be written or replaced, or did not read back as written
    InvalidCatalog,      // the content root's content.json or a catalog breaks the catalog's rules
    InvalidRegistration, // the id, type, path, settings or catalog cannot be registered in that content
    InvalidImport,       // the file is not what its type's loader reads
    ReplacesKeptFile,    // a write would replace content.json, a catalog, the build manifest, a build's source or
                         // another asset's file
    InvalidManifest,     // asset_build.json is not a build manifest this version reads
    InvalidDocument,     // a build's source document is not one its converter reads
    NoConverter,         // no converter takes that source's schema and version with those outputs
    InvalidReference,    // a path in a source names no registered asset of the type it needs
    GameRule,            // a value the output's format does not take
    CatalogMismatch,     // the manifest and the catalog say different things about an output
    CaseMismatch,        // a content path's file is stored under another spelling (case, Unicode normalization),
                         // which a platform whose names compare byte for byte does not find
    NotConfigured,       // the build directory names no content of that product (no bake.json it reads)
    BakeFailed,          // the product's content did not come up to date: the build could not start, or it or the
                         // assembly failed
};

[[nodiscard]] constexpr const char* ToString(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::ReadFailed: return "ReadFailed";
    case ErrorCode::WriteFailed: return "WriteFailed";
    case ErrorCode::InvalidCatalog: return "InvalidCatalog";
    case ErrorCode::InvalidRegistration: return "InvalidRegistration";
    case ErrorCode::InvalidImport: return "InvalidImport";
    case ErrorCode::ReplacesKeptFile: return "ReplacesKeptFile";
    case ErrorCode::InvalidManifest: return "InvalidManifest";
    case ErrorCode::InvalidDocument: return "InvalidDocument";
    case ErrorCode::NoConverter: return "NoConverter";
    case ErrorCode::InvalidReference: return "InvalidReference";
    case ErrorCode::GameRule: return "GameRule";
    case ErrorCode::CatalogMismatch: return "CatalogMismatch";
    case ErrorCode::CaseMismatch: return "CaseMismatch";
    case ErrorCode::NotConfigured: return "NotConfigured";
    case ErrorCode::BakeFailed: return "BakeFailed";
    }
    return "Unknown";
}

using Error = GYO::Engine::Base::Error<ErrorCode>;
static_assert(GYO::Engine::Base::CodedError<Error>);

template <class T>
using Result = GYO::Engine::Base::Result<T, Error>;

} // namespace asset_builder
