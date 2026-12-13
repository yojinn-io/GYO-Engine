#include "engine/shell/Schema.hpp"

#include <string>

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"

namespace GYO::Engine::Shell {
namespace {

using Kind = ValueShape::Kind;

// The keywords of one value's shape, inside an object the caller opened: type first, then the shape's bounds.
void WriteShape(Json::Writer& writer, const ValueShape& shape) {
    switch (shape.GetKind()) {
    case Kind::Boolean:
        writer.Key("type");
        writer.String("boolean");
        return;
    case Kind::Integer:
        writer.Key("type");
        writer.String("integer");
        if (shape.IntegerMinimum()) {
            writer.Key("minimum");
            writer.Int(*shape.IntegerMinimum());
        }
        if (shape.IntegerMaximum()) {
            writer.Key("maximum");
            writer.Int(*shape.IntegerMaximum());
        }
        return;
    case Kind::Number:
        writer.Key("type");
        writer.String("number");
        if (shape.NumberMinimum()) {
            writer.Key("minimum");
            writer.Double(*shape.NumberMinimum());
        }
        if (shape.NumberMaximum()) {
            writer.Key("maximum");
            writer.Double(*shape.NumberMaximum());
        }
        return;
    case Kind::String:
        writer.Key("type");
        writer.String("string");
        return;
    case Kind::Choice:
        writer.Key("type");
        writer.String("string");
        writer.Key("enum");
        writer.BeginArray();
        for (const std::string& choice : shape.Choices()) writer.String(choice);
        writer.EndArray();
        return;
    case Kind::Array:
        writer.Key("type");
        writer.String("array");
        writer.Key("items");
        writer.BeginObject();
        WriteShape(writer, shape.Item());
        writer.EndObject();
        if (shape.MinItems()) {
            writer.Key("minItems");
            writer.Uint(*shape.MinItems());
        }
        if (shape.MaxItems()) {
            writer.Key("maxItems");
            writer.Uint(*shape.MaxItems());
        }
        return;
    }
}

} // namespace

ShellResult<std::string> InputSchema(const OperationInfo& info) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    writer.Key("type");
    writer.String("object");
    writer.Key("properties");
    writer.BeginObject();
    bool anyRequired = false;
    for (const Parameter& parameter : info.parameters) {
        writer.Key(parameter.name);
        writer.BeginObject();
        WriteShape(writer, parameter.shape);
        writer.Key("description");
        writer.String(parameter.description);
        writer.EndObject();
        anyRequired = anyRequired || parameter.required;
    }
    writer.EndObject();
    if (anyRequired) {
        writer.Key("required");
        writer.BeginArray();
        for (const Parameter& parameter : info.parameters) {
            if (parameter.required) writer.String(parameter.name);
        }
        writer.EndArray();
    }
    writer.Key("additionalProperties");
    writer.Bool(false);
    writer.EndObject();
    if (auto finished = writer.Finish(); !finished) {
        return Base::Err(ShellFailure::Make(ShellFailureCode::WriteFailed,
                                            "the JSON Schema of " + info.name + " could not be written",
                                            Base::CauseDetail(finished.error())));
    }
    return text;
}

} // namespace GYO::Engine::Shell
