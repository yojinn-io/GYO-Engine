#pragma once

#include "item_editor/ItemRecord.hpp"

#include "engine/json/Writer.hpp"

// Writing a field's value, shared by FieldText and the document's text.
namespace item_editor::detail {

// The field's value (null for a missing optional one).
void WriteField(GYO::Engine::Json::Writer& writer, const ItemFields& fields, Field field);

// Whether the record has the field (the required ones always).
[[nodiscard]] bool HasField(const ItemFields& fields, Field field) noexcept;

} // namespace item_editor::detail
