#pragma once

#include <string>

#include "engine/shell/Operation.hpp"
#include "engine/shell/ShellFailure.hpp"

namespace GYO::Engine::Shell {

// The JSON Schema of an operation's arguments, as one line of JSON: an object with properties (in parameter order),
// required (when any parameter is) and additionalProperties false. It uses only keywords that draft 2020-12 and
// draft-07 read alike (type, properties, required, additionalProperties, enum, items, minItems, maxItems, minimum,
// maximum, description), and writes no "$schema". A value fits the schema exactly when a call takes it, but for
// integers beyond int64, which the schema does not bound and a call refuses.
// WriteFailed when a name, a description or a choice is not UTF-8, or there is no memory.
[[nodiscard]] ShellResult<std::string> InputSchema(const OperationInfo& info);

} // namespace GYO::Engine::Shell
