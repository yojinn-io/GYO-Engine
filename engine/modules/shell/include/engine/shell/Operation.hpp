#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "engine/json/Document.hpp"
#include "engine/shell/ShellFailure.hpp"
#include "engine/shell/ValueShape.hpp"

namespace GYO::Engine::Shell {

// One parameter of an operation: a member of the arguments object.
struct Parameter final {
    // The member's key; on the command line "_" is written "-" (cell_size: --cell-size).
    std::string name;
    ValueShape shape;
    std::string description;
    bool required = true;
    // On the command line: given by position, in the order of the parameters, rather than as --name value. A
    // positional parameter is not an Array.
    bool positional = false;
};

// A parameter given as a member of the arguments (--name value on the command line), required or not.
[[nodiscard]] Parameter Required(std::string name, ValueShape shape, std::string description);
[[nodiscard]] Parameter Optional(std::string name, ValueShape shape, std::string description);
// A required parameter given by position on the command line.
[[nodiscard]] Parameter Positional(std::string name, std::string description, ValueShape shape = ValueShape::String());

// What a call may change, for a front end to tell its user.
enum class Effect : std::uint8_t {
    ReadOnly = 1,  // changes nothing
    ChangesState,  // changes the context only
    WritesOutside, // writes files or other things outside the context
};

// What an operation is: everything but its handler. The name is the tool's choice and is not checked.
struct OperationInfo final {
    std::string name;
    std::string description;
    std::vector<Parameter> parameters;
    Effect effect = Effect::ReadOnly;
};

// What a handler answers: text for people (a command line prints it) and data for programs, a JSON object written
// with Json::Writer (empty when there is none).
struct Reply final {
    std::string text;
    std::string data;
};

class Arguments;

namespace Detail {
// The arguments checked against the operation's parameters: the Arguments of a call, or InvalidArguments naming the
// first value that does not fit (members in document order, then the missing ones in parameter order).
[[nodiscard]] ShellResult<Arguments> CheckArguments(const OperationInfo& info, Json::Value arguments);
} // namespace Detail

// The integer of a value a call checked as an Integer: a parameter, or an item of an array parameter. The same reading
// as the check (a whole number written 1, 1.0 or 1e0); a value that was not checked as an Integer is a Programmer
// Error.
[[nodiscard]] std::int64_t IntegerOf(Json::Value checked);

// The arguments of one call, after they were checked against the operation's parameters: every value has its
// parameter's shape. Reading a name the operation has no parameter for, a parameter of another kind, or one that is
// not there (see Has) is a Programmer Error. Valid while the info and the Document the arguments came from live.
class Arguments final {
public:
    [[nodiscard]] bool Has(std::string_view name) const;
    [[nodiscard]] bool Boolean(std::string_view name) const;
    [[nodiscard]] std::int64_t Integer(std::string_view name) const;
    [[nodiscard]] double Number(std::string_view name) const;
    // A String or a Choice.
    [[nodiscard]] std::string_view String(std::string_view name) const;
    // The items as the call checked them: read an Integer item with IntegerOf.
    [[nodiscard]] Json::ArrayView Array(std::string_view name) const;

private:
    friend ShellResult<Arguments> Detail::CheckArguments(const OperationInfo& info, Json::Value arguments);
    Arguments(const OperationInfo& info, Json::ObjectView values) noexcept : info_(&info), values_(values) {}

    [[nodiscard]] Json::Value Get(std::string_view name, ValueShape::Kind kind) const;

    const OperationInfo* info_;
    Json::ObjectView values_;
};

} // namespace GYO::Engine::Shell
