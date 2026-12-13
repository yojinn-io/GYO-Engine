#pragma once

#include <cstdint>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

namespace GYO::Engine::Shell {

// What went wrong in the shell itself; a handler's own failure is not one of these (it is passed on untouched, see
// OperationTable::Call). Zero is not a valid code; the numeric values are not a data contract.
enum class ShellFailureCode : std::uint8_t {
    // No operation has the name; detail: the name.
    UnknownOperation = 1,
    // The arguments do not fit the operation's parameters; detail: the JSON Pointer of the value ("(top)" for the
    // arguments themselves) and why.
    InvalidArguments,
    // JSON text could not be written (text that is not UTF-8, or no memory); detail: the json Module's cause.
    WriteFailed,
};

[[nodiscard]] const char* ToString(ShellFailureCode code) noexcept;

using ShellFailure = Base::Error<ShellFailureCode>;
static_assert(Base::CodedError<ShellFailure>);

template <class T>
using ShellResult = Base::Result<T, ShellFailure>;

} // namespace GYO::Engine::Shell
