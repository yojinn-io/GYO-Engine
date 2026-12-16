#include "engine/shell/CommandLine.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

namespace GYO::Engine::Shell {
namespace {

using Kind = ValueShape::Kind;

bool IsOption(const std::string_view word) noexcept { return word.starts_with("--"); }

// A parameter's name as the command line writes it: "_" as "-".
std::string Dashed(const std::string_view name) {
    std::string text(name);
    for (char& c : text) {
        if (c == '_') c = '-';
    }
    return text;
}

std::string Label(const Parameter& parameter) {
    return parameter.positional ? "<" + Dashed(parameter.name) + ">" : "--" + Dashed(parameter.name);
}

ShellFailure Invalid(const OperationInfo& info, const std::string_view what, const std::string_view why) {
    std::string detail(what);
    detail += ": ";
    detail += why;
    return ShellFailure::Make(ShellFailureCode::InvalidArguments,
                              "the command line does not fit the parameters of " + info.name, std::move(detail));
}

// Writes a JSON number word as written, when it is one (and a whole decimal number, for an Integer). JSON's grammar
// is the command line's: no "+1", ".5", "1.", "inf" or hex, whatever the locale.
bool WriteNumberWord(Json::Writer& writer, const std::string_view word, const bool whole) {
    const auto parsed = Json::Parse(word);
    if (!parsed) return false;
    const Json::Value value = parsed->Root();
    if (value.GetKind() != Json::Kind::Number || (whole && !value.IsIntegerLiteral())) return false;
    Json::WriteValue(writer, value);
    return true;
}

// Writes one word as a scalar of the shape; why it cannot be, otherwise.
std::optional<std::string> WriteScalarWord(Json::Writer& writer, const ValueShape& shape, const std::string_view word) {
    switch (shape.GetKind()) {
    case Kind::Boolean:
        if (word == "true" || word == "false") {
            writer.Bool(word == "true");
            return std::nullopt;
        }
        return "\"" + std::string(word) + "\" is not true or false";
    case Kind::Integer:
        if (WriteNumberWord(writer, word, true)) return std::nullopt;
        return "\"" + std::string(word) + "\" is not a whole decimal number";
    case Kind::Number:
        if (WriteNumberWord(writer, word, false)) return std::nullopt;
        return "\"" + std::string(word) + "\" is not a number";
    case Kind::String:
    case Kind::Choice:
        writer.String(word);
        return std::nullopt;
    case Kind::Array: break;
    }
    return "an array cannot be written here on the command line";
}

// One item of an Array parameter: a scalar, or an array of scalars written comma-separated.
std::optional<std::string> WriteItemWord(Json::Writer& writer, const ValueShape& item, const std::string_view word) {
    if (item.GetKind() != Kind::Array) return WriteScalarWord(writer, item, word);
    if (item.Item().GetKind() == Kind::Array) return "items of arrays of arrays cannot be written on the command line";
    writer.BeginArray();
    std::size_t start = 0;
    while (true) {
        const std::size_t comma = word.find(',', start);
        const std::string_view part = word.substr(start, comma == std::string_view::npos ? word.npos : comma - start);
        if (auto why = WriteScalarWord(writer, item.Item(), part)) return why;
        if (comma == std::string_view::npos) break;
        start = comma + 1;
    }
    writer.EndArray();
    return std::nullopt;
}

std::string Placeholder(const ValueShape& shape) {
    switch (shape.GetKind()) {
    case Kind::Boolean: return "<true|false>";
    case Kind::Integer: return "<integer>";
    case Kind::Number: return "<number>";
    case Kind::String: return "<string>";
    case Kind::Choice: {
        std::string text = "<";
        for (const std::string& choice : shape.Choices()) {
            if (text.size() > 1) text += '|';
            text += choice;
        }
        return text + ">";
    }
    case Kind::Array: {
        const ValueShape& item = shape.Item();
        if (item.GetKind() == Kind::Array) return "<...>";
        std::string one = Placeholder(item);
        one = one.substr(1, one.size() - 2);
        if (shape.MinItems() && shape.MaxItems() && *shape.MinItems() == *shape.MaxItems() && *shape.MaxItems() > 0) {
            std::string text = "<";
            for (std::size_t index = 0; index < *shape.MaxItems(); ++index) text += (index > 0 ? "," : "") + one;
            return text + ">";
        }
        return "<" + one + ",...>";
    }
    }
    return {};
}

} // namespace

ShellResult<std::string> ArgumentsFromCommandLine(const OperationInfo& info, const std::span<const std::string> words) {
    const std::size_t count = info.parameters.size();
    std::vector<std::vector<std::string_view>> given(count);
    std::vector<std::size_t> positionals;
    for (std::size_t index = 0; index < count; ++index) {
        if (info.parameters[index].positional) {
            GYO_ASSERT(info.parameters[index].shape.GetKind() != Kind::Array);
            positionals.push_back(index);
        }
    }
    std::size_t nextPositional = 0;
    for (std::size_t at = 0; at < words.size(); ++at) {
        const std::string_view word = words[at];
        if (!IsOption(word)) {
            if (nextPositional == positionals.size()) {
                return Base::Err(Invalid(info, "\"" + std::string(word) + "\"", "one word more than it takes"));
            }
            given[positionals[nextPositional++]].push_back(word);
            continue;
        }
        std::optional<std::size_t> found;
        for (std::size_t index = 0; index < count; ++index) {
            const Parameter& parameter = info.parameters[index];
            if (!parameter.positional && "--" + Dashed(parameter.name) == word) found = index;
        }
        if (!found) return Base::Err(Invalid(info, word, "not an option it takes"));
        const ValueShape& shape = info.parameters[*found].shape;
        if (shape.GetKind() != Kind::Array && !given[*found].empty()) {
            return Base::Err(Invalid(info, word, "given twice"));
        }
        if (shape.GetKind() == Kind::Boolean) {
            given[*found].push_back("true");
            continue;
        }
        if (at + 1 == words.size() || IsOption(words[at + 1])) return Base::Err(Invalid(info, word, "needs a value"));
        given[*found].push_back(words[++at]);
    }

    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    for (std::size_t index = 0; index < count; ++index) {
        if (given[index].empty()) continue;
        const Parameter& parameter = info.parameters[index];
        writer.Key(parameter.name);
        std::optional<std::string> why;
        if (parameter.shape.GetKind() == Kind::Array) {
            writer.BeginArray();
            for (const std::string_view word : given[index]) {
                why = WriteItemWord(writer, parameter.shape.Item(), word);
                if (why) break;
            }
            if (!why) writer.EndArray();
        } else {
            why = WriteScalarWord(writer, parameter.shape, given[index].front());
        }
        if (why) return Base::Err(Invalid(info, Label(parameter), *why));
    }
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        if (finished.error().code == Json::JsonErrorCode::NotRepresentable) {
            return Base::Err(Invalid(info, "a word", "not UTF-8"));
        }
        return Base::Err(ShellFailure::Make(ShellFailureCode::WriteFailed,
                                            "the arguments of " + info.name + " could not be written",
                                            Base::CauseDetail(finished.error())));
    }
    return text;
}

std::string Usage(const OperationInfo& info) {
    std::string text;
    const auto append = [&text](const std::string& part) {
        if (!text.empty()) text += ' ';
        text += part;
    };
    for (const Parameter& parameter : info.parameters) {
        if (!parameter.positional) continue;
        const std::string word = "<" + Dashed(parameter.name) + ">";
        append(parameter.required ? word : "[" + word + "]");
    }
    for (const Parameter& parameter : info.parameters) {
        if (parameter.positional) continue;
        const std::string option = "--" + Dashed(parameter.name);
        if (parameter.shape.GetKind() == Kind::Boolean) {
            append(parameter.required ? option : "[" + option + "]");
        } else if (parameter.shape.GetKind() == Kind::Array) {
            const std::string one = option + " " + Placeholder(parameter.shape.Item());
            append(parameter.required ? one + " [" + one + "]..." : "[" + one + "]...");
        } else {
            const std::string one = option + " " + Placeholder(parameter.shape);
            append(parameter.required ? one : "[" + one + "]");
        }
    }
    return text;
}

} // namespace GYO::Engine::Shell
