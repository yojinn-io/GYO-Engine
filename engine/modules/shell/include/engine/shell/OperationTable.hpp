#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/JsonError.hpp"
#include "engine/shell/Operation.hpp"
#include "engine/shell/ShellFailure.hpp"

// The command layer: each operation registered once, with its name, its parameters and its handler, and called by
// name from any front end (keys, a command line, tests). See docs/architecture/target/v2/shell.zh-Hant.md.
//
//     Shell::OperationTable<Document, Error> table;
//     table.Add({.name = "doc.undo", .description = "Undo the last step", .effect = Shell::Effect::ChangesState},
//               [](Document& document, const Shell::Arguments&) -> Result<Shell::Reply> { ... });
//     auto arguments = Json::Parse("{}");
//     auto called = table.Call(document, "doc.undo", arguments->Root());
//     if (!called) ...;           // ShellFailure: no such operation, or the arguments do not fit
//     else if (!*called) ...;     // the handler's own Error, untouched
//     else ... (*called)->text ...;

namespace GYO::Engine::Shell {

namespace Detail {
[[nodiscard]] std::optional<std::size_t> IndexOf(std::span<const OperationInfo> infos, std::string_view name) noexcept;
[[nodiscard]] ShellFailure UnknownOperation(std::string_view name);
[[nodiscard]] ShellFailure NotJson(const Json::JsonError& error);
} // namespace Detail

// Context is the state the handlers work on (the tool's own); the table does not know what it is. E is the handlers'
// own Runtime Error, which a call passes on untouched. Not synchronised: a front end on another thread queues its
// calls itself.
template <class Context, Base::CodedError E>
class OperationTable final {
public:
    using HandlerResult = Base::Result<Reply, E>;
    using Handler = std::function<HandlerResult(Context&, const Arguments&)>;
    // Outer: the shell's failure, the handler not called. Inner: the handler's own result.
    using CallResult = ShellResult<HandlerResult>;

    // Adds an operation. One with the same name is replaced and keeps its place; true then.
    bool Add(OperationInfo info, Handler handler) {
        if (const auto index = Detail::IndexOf(infos_, info.name)) {
            infos_[*index] = std::move(info);
            handlers_[*index] = std::move(handler);
            return true;
        }
        infos_.push_back(std::move(info));
        handlers_.push_back(std::move(handler));
        return false;
    }

    // In the order they were first added.
    [[nodiscard]] std::span<const OperationInfo> Infos() const noexcept { return infos_; }

    [[nodiscard]] const OperationInfo* Find(const std::string_view name) const noexcept {
        const auto index = Detail::IndexOf(infos_, name);
        return index ? &infos_[*index] : nullptr;
    }

    // Runs the operation's handler on the checked arguments, on this thread, and returns what it returns.
    [[nodiscard]] CallResult Call(Context& context, const std::string_view name, const Json::Value arguments) const {
        const auto index = Detail::IndexOf(infos_, name);
        if (!index) return Base::Err(Detail::UnknownOperation(name));
        return CallAt(context, *index, arguments);
    }

    // Call with the arguments as JSON text (ArgumentsFromCommandLine's, a window's, a test's): InvalidArguments when
    // the text is not JSON (detail: the json Module's cause), after the name was found.
    [[nodiscard]] CallResult CallText(Context& context, const std::string_view name,
                                      const std::string_view arguments) const {
        const auto index = Detail::IndexOf(infos_, name);
        if (!index) return Base::Err(Detail::UnknownOperation(name));
        const auto document = Json::Parse(arguments);
        if (!document) return Base::Err(Detail::NotJson(document.error()));
        return CallAt(context, *index, document->Root());
    }

private:
    [[nodiscard]] CallResult CallAt(Context& context, const std::size_t index, const Json::Value arguments) const {
        auto checked = Detail::CheckArguments(infos_[index], arguments);
        if (!checked) return Base::Err(std::move(checked).error());
        return CallResult(handlers_[index](context, *checked));
    }

    std::vector<OperationInfo> infos_;
    std::vector<Handler> handlers_; // handlers_[i] is infos_[i]'s
};

} // namespace GYO::Engine::Shell
