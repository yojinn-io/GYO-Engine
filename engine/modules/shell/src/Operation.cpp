#include "engine/shell/Operation.hpp"

#include <cstddef>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "engine/base/Assert.hpp"
#include "engine/shell/OperationTable.hpp"

#include "WholeNumber.hpp"

namespace GYO::Engine::Shell {

const char* ToString(const ShellFailureCode code) noexcept {
    switch (code) {
    case ShellFailureCode::UnknownOperation: return "UnknownOperation";
    case ShellFailureCode::InvalidArguments: return "InvalidArguments";
    case ShellFailureCode::WriteFailed: return "WriteFailed";
    }
    return "Unknown";
}

namespace {

using Kind = ValueShape::Kind;

const Parameter* ParameterOf(const OperationInfo& info, const std::string_view name) noexcept {
    for (const Parameter& parameter : info.parameters) {
        if (parameter.name == name) return &parameter;
    }
    return nullptr;
}

// A JSON Pointer reference token (RFC 6901): "~" as "~0", "/" as "~1".
void AppendToken(std::string& pointer, const std::string_view token) {
    pointer += '/';
    for (const char c : token) {
        if (c == '~') {
            pointer += "~0";
        } else if (c == '/') {
            pointer += "~1";
        } else {
            pointer += c;
        }
    }
}

// A bound for people: the shortest "%g" form ("0.5", "16", "1e+30").
std::string NumberText(const double number) {
    char text[32];
    std::snprintf(text, sizeof text, "%g", number);
    return text;
}

std::string Join(const std::span<const std::string> words) {
    std::string text;
    for (const std::string& word : words) {
        if (!text.empty()) text += ", ";
        text += word;
    }
    return text;
}

// Why the value does not have the shape, or nullopt when it does. On a failure pointer is left at the value that does
// not fit; otherwise it is as it was.
std::optional<std::string> Misfit(const ValueShape& shape, const Json::Value value, std::string& pointer) {
    if (value.GetKind() == Json::Kind::Null) return "null is not a value (leave the member out)";
    switch (shape.GetKind()) {
    case Kind::Boolean:
        if (value.GetKind() != Json::Kind::Bool) return "not a boolean";
        return std::nullopt;
    case Kind::Integer: {
        const Detail::WholeNumber number = Detail::ReadWholeNumber(value);
        switch (number.read) {
        case Detail::WholeNumberRead::NotANumber: return "not an integer";
        case Detail::WholeNumberRead::NotWhole: return "not a whole number";
        case Detail::WholeNumberRead::OutOfRange: return "beyond the 64-bit integer range";
        case Detail::WholeNumberRead::Fits: break;
        }
        if (shape.IntegerMinimum() && number.value < *shape.IntegerMinimum()) {
            return "below the minimum " + std::to_string(*shape.IntegerMinimum());
        }
        if (shape.IntegerMaximum() && number.value > *shape.IntegerMaximum()) {
            return "above the maximum " + std::to_string(*shape.IntegerMaximum());
        }
        return std::nullopt;
    }
    case Kind::Number: {
        if (value.GetKind() != Json::Kind::Number) return "not a number";
        const double number = *value.AsDouble();
        if (shape.NumberMinimum() && number < *shape.NumberMinimum()) {
            return "below the minimum " + NumberText(*shape.NumberMinimum());
        }
        if (shape.NumberMaximum() && number > *shape.NumberMaximum()) {
            return "above the maximum " + NumberText(*shape.NumberMaximum());
        }
        return std::nullopt;
    }
    case Kind::String:
        if (value.GetKind() != Json::Kind::String) return "not a string";
        return std::nullopt;
    case Kind::Choice: {
        if (value.GetKind() != Json::Kind::String) return "not a string";
        const std::string_view text = *value.AsString();
        for (const std::string& choice : shape.Choices()) {
            if (choice == text) return std::nullopt;
        }
        return "not one of " + Join(shape.Choices());
    }
    case Kind::Array: {
        if (value.GetKind() != Json::Kind::Array) return "not an array";
        const Json::ArrayView items = *value.AsArray();
        if (shape.MinItems() && items.Size() < *shape.MinItems()) {
            return "fewer than " + std::to_string(*shape.MinItems()) + " items";
        }
        if (shape.MaxItems() && items.Size() > *shape.MaxItems()) {
            return "more than " + std::to_string(*shape.MaxItems()) + " items";
        }
        std::size_t index = 0;
        for (const Json::Value item : items) {
            const std::size_t length = pointer.size();
            AppendToken(pointer, std::to_string(index));
            if (auto why = Misfit(shape.Item(), item, pointer)) return why;
            pointer.resize(length);
            ++index;
        }
        return std::nullopt;
    }
    }
    GYO_ASSERT(false);
    return std::nullopt;
}

ShellFailure Invalid(const OperationInfo& info, const std::string& pointer, const std::string_view why) {
    std::string detail = pointer.empty() ? std::string("(top)") : pointer;
    detail += ": ";
    detail += why;
    return ShellFailure::Make(ShellFailureCode::InvalidArguments,
                              "the arguments do not fit the parameters of " + info.name, std::move(detail));
}

} // namespace

namespace Detail {

std::optional<std::size_t> IndexOf(const std::span<const OperationInfo> infos, const std::string_view name) noexcept {
    for (std::size_t index = 0; index < infos.size(); ++index) {
        if (infos[index].name == name) return index;
    }
    return std::nullopt;
}

ShellFailure UnknownOperation(const std::string_view name) {
    return ShellFailure::Make(ShellFailureCode::UnknownOperation, "no operation has this name", std::string(name));
}

ShellFailure NotJson(const Json::JsonError& error) {
    return ShellFailure::Make(ShellFailureCode::InvalidArguments, "the arguments are not JSON", Base::CauseDetail(error));
}

ShellResult<Arguments> CheckArguments(const OperationInfo& info, const Json::Value arguments) {
    const auto values = arguments.AsObject();
    if (!values) return Base::Err(Invalid(info, {}, "not an object"));
    std::string pointer;
    for (const Json::Member& member : *values) {
        pointer.clear();
        AppendToken(pointer, member.key);
        const Parameter* parameter = ParameterOf(info, member.key);
        if (!parameter) return Base::Err(Invalid(info, pointer, "not a parameter of this operation"));
        if (auto why = Misfit(parameter->shape, member.value, pointer)) return Base::Err(Invalid(info, pointer, *why));
    }
    for (const Parameter& parameter : info.parameters) {
        if (parameter.required && !values->Find(parameter.name)) {
            pointer.clear();
            AppendToken(pointer, parameter.name);
            return Base::Err(Invalid(info, pointer, "missing"));
        }
    }
    return Arguments(info, *values);
}

} // namespace Detail

Json::Value Arguments::Get(const std::string_view name, const Kind kind) const {
    const Parameter* parameter = ParameterOf(*info_, name);
    GYO_ASSERT(parameter != nullptr);
    GYO_ASSERT(parameter->shape.GetKind() == kind ||
               (kind == Kind::String && parameter->shape.GetKind() == Kind::Choice));
    const auto value = values_.Find(name);
    GYO_ASSERT(value.has_value());
    return *value;
}

bool Arguments::Has(const std::string_view name) const {
    GYO_ASSERT(ParameterOf(*info_, name) != nullptr);
    return values_.Find(name).has_value();
}

bool Arguments::Boolean(const std::string_view name) const { return *Get(name, Kind::Boolean).AsBool(); }

Parameter Required(std::string name, ValueShape shape, std::string description) {
    return {.name = std::move(name), .shape = std::move(shape), .description = std::move(description), .required = true,
            .positional = false};
}

Parameter Optional(std::string name, ValueShape shape, std::string description) {
    return {.name = std::move(name), .shape = std::move(shape), .description = std::move(description), .required = false,
            .positional = false};
}

Parameter Positional(std::string name, std::string description, ValueShape shape) {
    return {.name = std::move(name), .shape = std::move(shape), .description = std::move(description), .required = true,
            .positional = true};
}

std::int64_t IntegerOf(const Json::Value checked) {
    const Detail::WholeNumber number = Detail::ReadWholeNumber(checked);
    GYO_ASSERT(number.read == Detail::WholeNumberRead::Fits);
    return number.value;
}

std::int64_t Arguments::Integer(const std::string_view name) const { return IntegerOf(Get(name, Kind::Integer)); }

double Arguments::Number(const std::string_view name) const { return *Get(name, Kind::Number).AsDouble(); }

std::string_view Arguments::String(const std::string_view name) const { return *Get(name, Kind::String).AsString(); }

Json::ArrayView Arguments::Array(const std::string_view name) const { return *Get(name, Kind::Array).AsArray(); }

} // namespace GYO::Engine::Shell
