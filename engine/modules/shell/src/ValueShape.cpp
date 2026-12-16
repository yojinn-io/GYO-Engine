#include "engine/shell/ValueShape.hpp"

#include <utility>

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Shell {

ValueShape ValueShape::Boolean() { return ValueShape(Kind::Boolean); }

ValueShape ValueShape::Integer(const std::optional<std::int64_t> minimum, const std::optional<std::int64_t> maximum) {
    ValueShape shape(Kind::Integer);
    shape.integerMinimum_ = minimum;
    shape.integerMaximum_ = maximum;
    return shape;
}

ValueShape ValueShape::Number(const std::optional<double> minimum, const std::optional<double> maximum) {
    ValueShape shape(Kind::Number);
    shape.numberMinimum_ = minimum;
    shape.numberMaximum_ = maximum;
    return shape;
}

ValueShape ValueShape::String() { return ValueShape(Kind::String); }

ValueShape ValueShape::Choice(std::vector<std::string> choices) {
    ValueShape shape(Kind::Choice);
    shape.choices_ = std::move(choices);
    return shape;
}

ValueShape ValueShape::ArrayOf(ValueShape item, const std::optional<std::size_t> minItems,
                               const std::optional<std::size_t> maxItems) {
    ValueShape shape(Kind::Array);
    shape.item_ = std::make_shared<const ValueShape>(std::move(item));
    shape.minItems_ = minItems;
    shape.maxItems_ = maxItems;
    return shape;
}

const ValueShape& ValueShape::Item() const {
    GYO_ASSERT(kind_ == Kind::Array);
    return *item_;
}

} // namespace GYO::Engine::Shell
