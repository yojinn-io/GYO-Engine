#pragma once

#include <string>
#include <utility>

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ShellFailure.hpp"

namespace GYO::Engine::Shell {

// The JSON text of an object whose members write writes with the Json::Writer it is given: a call's arguments, or a
// reply's data. WriteFailed when the writer refuses (a text that is not UTF-8).
//
//     auto arguments = Shell::ObjectText([&](Json::Writer& writer) { writer.Key("path"); writer.String(path); });
template <class Write>
[[nodiscard]] ShellResult<std::string> ObjectText(Write&& write) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    std::forward<Write>(write)(writer);
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(ShellFailure::Make(ShellFailureCode::WriteFailed, "the JSON object could not be written",
                                            Base::CauseDetail(finished.error())));
    }
    return text;
}

} // namespace GYO::Engine::Shell
