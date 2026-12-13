#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace GYO::Engine::Shell {

// What one value of an operation's arguments may be. Made by the factories; the checks of a call, the JSON Schema and
// the command line all read the same shape (Design Invariant SH-2 of docs/architecture/target/v2/shell.zh-Hant.md).
//
//     ValueShape::ArrayOf(ValueShape::Integer(), 3, 3)   // a cell: [x, y, z]
//     ValueShape::Choice({"add", "sub", "paint"})
class ValueShape final {
public:
    enum class Kind : std::uint8_t { Boolean = 1, Integer, Number, String, Choice, Array };

    // true or false.
    [[nodiscard]] static ValueShape Boolean();
    // A number whose value is whole ("1", and as JSON Schema's integer also "1.0" and "1e3") and fits int64, within
    // [minimum, maximum] when given.
    [[nodiscard]] static ValueShape Integer(std::optional<std::int64_t> minimum = {},
                                            std::optional<std::int64_t> maximum = {});
    // Any number, within [minimum, maximum] when given.
    [[nodiscard]] static ValueShape Number(std::optional<double> minimum = {}, std::optional<double> maximum = {});
    // Any string.
    [[nodiscard]] static ValueShape String();
    // A string that is one of choices.
    [[nodiscard]] static ValueShape Choice(std::vector<std::string> choices);
    // An array whose every item has the shape item, with minItems to maxItems items when given.
    [[nodiscard]] static ValueShape ArrayOf(ValueShape item, std::optional<std::size_t> minItems = {},
                                            std::optional<std::size_t> maxItems = {});

    [[nodiscard]] Kind GetKind() const noexcept { return kind_; }
    // Integer only.
    [[nodiscard]] const std::optional<std::int64_t>& IntegerMinimum() const noexcept { return integerMinimum_; }
    [[nodiscard]] const std::optional<std::int64_t>& IntegerMaximum() const noexcept { return integerMaximum_; }
    // Number only.
    [[nodiscard]] const std::optional<double>& NumberMinimum() const noexcept { return numberMinimum_; }
    [[nodiscard]] const std::optional<double>& NumberMaximum() const noexcept { return numberMaximum_; }
    // Choice only.
    [[nodiscard]] std::span<const std::string> Choices() const noexcept { return choices_; }
    // Array only: calling it on another kind is a Programmer Error.
    [[nodiscard]] const ValueShape& Item() const;
    [[nodiscard]] const std::optional<std::size_t>& MinItems() const noexcept { return minItems_; }
    [[nodiscard]] const std::optional<std::size_t>& MaxItems() const noexcept { return maxItems_; }

private:
    explicit ValueShape(Kind kind) noexcept : kind_(kind) {}

    Kind kind_;
    std::optional<std::int64_t> integerMinimum_;
    std::optional<std::int64_t> integerMaximum_;
    std::optional<double> numberMinimum_;
    std::optional<double> numberMaximum_;
    std::vector<std::string> choices_;
    // Shared and immutable, so copying a shape copies no tree.
    std::shared_ptr<const ValueShape> item_;
    std::optional<std::size_t> minItems_;
    std::optional<std::size_t> maxItems_;
};

} // namespace GYO::Engine::Shell
