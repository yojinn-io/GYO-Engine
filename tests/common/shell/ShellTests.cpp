#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/CommandLine.hpp"
#include "engine/shell/ObjectText.hpp"
#include "engine/shell/OperationTable.hpp"
#include "engine/shell/Schema.hpp"

// The shell Module (shell.zh-Hant.md; declaration shell-declaration.zh-Hant.md section 7): the table, the checks of a
// call, the JSON Schema and the command line, on a context and an error type of the test's own.

namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::ValueShape;

// ---- the test's context and error

enum class NoteCode : std::uint8_t { Refused = 1, Other };
[[nodiscard]] const char* ToString(const NoteCode code) noexcept { return code == NoteCode::Refused ? "Refused" : "Other"; }
using NoteError = Base::Error<NoteCode>;

struct Notebook final {
    std::vector<std::string> calls;
    std::int64_t total = 0;
};

using Table = Shell::OperationTable<Notebook, NoteError>;

Json::Document Parse(const std::string_view text) {
    auto document = Json::Parse(text);
    REQUIRE_MESSAGE(document.has_value(), text);
    return std::move(document).value();
}

Shell::Parameter Param(std::string name, ValueShape shape, const bool required = true, const bool positional = false) {
    return {.name = std::move(name), .shape = std::move(shape), .description = "", .required = required,
            .positional = positional};
}

Shell::OperationInfo Info(std::string name, std::vector<Shell::Parameter> parameters = {},
                          const Shell::Effect effect = Shell::Effect::ChangesState) {
    return {.name = std::move(name), .description = "", .parameters = std::move(parameters), .effect = effect};
}

// Records its name; replies with text "ran <name>".
Table::Handler Recorder(std::string name) {
    return [name](Notebook& book, const Shell::Arguments&) -> Table::HandlerResult {
        book.calls.push_back(name);
        return Shell::Reply{.text = "ran " + name, .data = {}};
    };
}

Table::CallResult CallText(const Table& table, Notebook& book, const std::string_view name, const std::string_view json) {
    const Json::Document arguments = Parse(json);
    return table.Call(book, name, arguments.Root());
}

// The detail of an InvalidArguments the call ends in.
std::string InvalidDetail(const Table::CallResult& called) {
    REQUIRE_FALSE(called.has_value());
    CHECK(called.error().code == Shell::ShellFailureCode::InvalidArguments);
    return called.error().detail;
}

// The operation of schema_cases.json.
Shell::OperationInfo CaseOperation() {
    auto described = [](std::string name, ValueShape shape, std::string description, const bool required) {
        return Shell::Parameter{.name = std::move(name), .shape = std::move(shape),
                                .description = std::move(description), .required = required, .positional = false};
    };
    return Info("case.op",
                {described("flag", ValueShape::Boolean(), "A flag", false),
                 described("count", ValueShape::Integer(0, 10), "How many", true),
                 described("scale", ValueShape::Number(-1.0, 2.5), "How large", false),
                 described("name", ValueShape::String(), "A name", false),
                 described("mode", ValueShape::Choice({"add", "sub"}), "What to do", false),
                 described("cells", ValueShape::ArrayOf(ValueShape::ArrayOf(ValueShape::Integer(), 3, 3), 1, 2),
                           "Cells", false)});
}

std::string ReadCasesFile() {
    std::ifstream file(GYO_SHELL_SCHEMA_CASES, std::ios::binary);
    REQUIRE(file.good());
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::string Compact(const Json::Value value) {
    std::string text;
    Json::Writer writer(text);
    Json::WriteValue(writer, value);
    REQUIRE(writer.Finish().has_value());
    return text;
}

Shell::ShellResult<std::string> FromWords(const Shell::OperationInfo& info, std::initializer_list<std::string> words) {
    const std::vector<std::string> list(words);
    return Shell::ArgumentsFromCommandLine(info, list);
}

std::string WordsOk(const Shell::OperationInfo& info, std::initializer_list<std::string> words) {
    auto converted = FromWords(info, words);
    REQUIRE_MESSAGE(converted.has_value(), (converted ? "" : Base::Describe(converted.error())));
    return *converted;
}

std::string WordsRefused(const Shell::OperationInfo& info, std::initializer_list<std::string> words) {
    auto converted = FromWords(info, words);
    REQUIRE_MESSAGE(!converted.has_value(), (converted ? *converted : ""));
    CHECK(converted.error().code == Shell::ShellFailureCode::InvalidArguments);
    return converted.error().detail;
}

} // namespace

// ---- the table

TEST_CASE("[sh-add-order] operations keep the order they were first added; one added again is replaced in place") {
    Table table;
    CHECK_FALSE(table.Add(Info("a"), Recorder("a1")));
    CHECK_FALSE(table.Add(Info("b"), Recorder("b")));
    CHECK_FALSE(table.Add(Info("c"), Recorder("c")));
    CHECK(table.Add(Info("a", {}, Shell::Effect::ReadOnly), Recorder("a2")));
    REQUIRE(table.Infos().size() == 3);
    CHECK(table.Infos()[0].name == "a");
    CHECK(table.Infos()[0].effect == Shell::Effect::ReadOnly);
    CHECK(table.Infos()[1].name == "b");
    CHECK(table.Infos()[2].name == "c");
    REQUIRE(table.Find("c") != nullptr);
    CHECK(table.Find("c") == &table.Infos()[2]);
    CHECK(table.Find("d") == nullptr);

    Notebook book;
    const auto called = CallText(table, book, "a", "{}");
    REQUIRE(called.has_value());
    REQUIRE(called->has_value());
    CHECK((*called)->text == "ran a2");
    CHECK(book.calls == std::vector<std::string>{"a2"});
}

TEST_CASE("[sh-unknown] a name no operation has is UnknownOperation, and no handler runs") {
    Table table;
    table.Add(Info("known"), Recorder("known"));
    Notebook book;
    const auto called = CallText(table, book, "unknown", "{}");
    REQUIRE_FALSE(called.has_value());
    CHECK(called.error().code == Shell::ShellFailureCode::UnknownOperation);
    CHECK(called.error().detail == "unknown");
    CHECK(book.calls.empty());
}

TEST_CASE("[sh-call-text] CallText parses the arguments after it found the name") {
    Table table;
    table.Add(Info("count", {Param("n", ValueShape::Integer())}),
              [](Notebook& book, const Shell::Arguments& arguments) -> Table::HandlerResult {
                  book.total += arguments.Integer("n");
                  return Shell::Reply{};
              });
    Notebook book;
    const auto unknown = table.CallText(book, "other", "not json");
    REQUIRE_FALSE(unknown.has_value());
    CHECK(unknown.error().code == Shell::ShellFailureCode::UnknownOperation);
    const auto notJson = table.CallText(book, "count", "{\"n\":");
    REQUIRE_FALSE(notJson.has_value());
    CHECK(notJson.error().code == Shell::ShellFailureCode::InvalidArguments);
    CHECK(notJson.error().message == "the arguments are not JSON");
    CHECK_FALSE(notJson.error().detail.empty());
    CHECK(InvalidDetail(table.CallText(book, "count", "{}")) == "/n: missing");
    const auto called = table.CallText(book, "count", R"({"n":5})");
    REQUIRE(called.has_value());
    CHECK(called->has_value());
    CHECK(book.total == 5);
}

TEST_CASE("[sh-handler-error] the handler's own failure comes back untouched, inside a successful call") {
    Table table;
    table.Add(Info("fails"), [](Notebook& book, const Shell::Arguments&) -> Table::HandlerResult {
        book.calls.push_back("fails");
        return Base::Err(NoteError::Make(NoteCode::Refused, "the notebook is full", "page 12"));
    });
    Notebook book;
    const auto called = CallText(table, book, "fails", "{}");
    REQUIRE(called.has_value());
    REQUIRE_FALSE(called->has_value());
    CHECK(called->error().code == NoteCode::Refused);
    CHECK(called->error().message == "the notebook is full");
    CHECK(called->error().detail == "page 12");
    CHECK(Base::Describe(called->error()) == "Refused: the notebook is full (page 12)");
    CHECK(book.calls == std::vector<std::string>{"fails"});
}

TEST_CASE("[sh-reply] the handler's reply and its reading of the arguments") {
    Table table;
    table.Add(Info("read", {Param("flag", ValueShape::Boolean()), Param("count", ValueShape::Integer()),
                            Param("scale", ValueShape::Number()), Param("name", ValueShape::String()),
                            Param("mode", ValueShape::Choice({"add", "sub"})),
                            Param("list", ValueShape::ArrayOf(ValueShape::Integer())),
                            Param("maybe", ValueShape::String(), false)}),
              [](Notebook& book, const Shell::Arguments& arguments) -> Table::HandlerResult {
                  CHECK(arguments.Boolean("flag"));
                  CHECK(arguments.Integer("count") == 7);
                  CHECK(arguments.Number("scale") == 0.5);
                  CHECK(arguments.String("name") == "pen");
                  CHECK(arguments.String("mode") == "sub");
                  CHECK(arguments.Array("list").Size() == 2);
                  CHECK(arguments.Has("count"));
                  CHECK_FALSE(arguments.Has("maybe"));
                  book.total = arguments.Integer("count");
                  return Shell::Reply{.text = "seven", .data = "{\"count\":7}"};
              });
    Notebook book;
    const auto called = CallText(
        table, book, "read",
        R"({"flag": true, "count": 7.0, "scale": 0.5, "name": "pen", "mode": "sub", "list": [1, 2]})");
    REQUIRE(called.has_value());
    REQUIRE(called->has_value());
    CHECK((*called)->text == "seven");
    CHECK((*called)->data == "{\"count\":7}");
    CHECK(book.total == 7);
}

TEST_CASE("[sh-integer-of] an Integer item of an array reads as the check read it") {
    Table table;
    table.Add(Info("cells", {Param("cells", ValueShape::ArrayOf(ValueShape::ArrayOf(ValueShape::Integer(), 3, 3)))}),
              [](Notebook& book, const Shell::Arguments& arguments) -> Table::HandlerResult {
                  for (const Json::Value cell : arguments.Array("cells"))
                      for (const Json::Value coordinate : *cell.AsArray()) book.total += Shell::IntegerOf(coordinate);
                  return Shell::Reply{};
              });
    Notebook book;
    const auto called = CallText(table, book, "cells", R"({"cells": [[1.0, 2e0, -3], [4, 0.5e1, 6E0]]})");
    REQUIRE(called.has_value());
    REQUIRE(called->has_value());
    CHECK(book.total == 15);
}

TEST_CASE("[sh-object-text] ObjectText writes the members as one object, and a text that is not UTF-8 is WriteFailed") {
    const auto written = Shell::ObjectText([](Json::Writer& writer) {
        writer.Key("path");
        writer.String("a \"b\".json");
        writer.Key("n");
        writer.Int(-2);
    });
    REQUIRE(written.has_value());
    CHECK(*written == R"({"path":"a \"b\".json","n":-2})");
    const auto bad = Shell::ObjectText([](Json::Writer& writer) {
        writer.Key("path");
        writer.String("\xff");
    });
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code == Shell::ShellFailureCode::WriteFailed);
}

TEST_CASE("[sh-parameter-makers] Required, Optional and Positional say how the parameter is given") {
    const Shell::Parameter required = Shell::Required("a", ValueShape::Integer(), "A");
    CHECK((required.required && !required.positional && required.shape.GetKind() == ValueShape::Kind::Integer));
    CHECK(required.description == "A");
    const Shell::Parameter optional = Shell::Optional("b", ValueShape::Boolean(), "B");
    CHECK((!optional.required && !optional.positional));
    const Shell::Parameter word = Shell::Positional("c", "C");
    CHECK((word.required && word.positional && word.shape.GetKind() == ValueShape::Kind::String));
    CHECK(Shell::Positional("d", "D", ValueShape::Choice({"x"})).shape.GetKind() == ValueShape::Kind::Choice);
}

// ---- the checks of a call

TEST_CASE("[sh-check-object] the arguments are an object") {
    Table table;
    table.Add(Info("op"), Recorder("op"));
    Notebook book;
    for (const std::string_view text : {"[]", "1", "\"x\"", "null", "true"}) {
        CHECK(InvalidDetail(CallText(table, book, "op", text)) == "(top): not an object");
    }
    CHECK(book.calls.empty());
}

TEST_CASE("[sh-check-required] a missing required parameter is refused; a missing optional one is not there") {
    Table table;
    table.Add(Info("op", {Param("needed", ValueShape::String()), Param("later", ValueShape::String()),
                          Param("maybe", ValueShape::String(), false)}),
              Recorder("op"));
    Notebook book;
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"later": "b"})")) == "/needed: missing");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"needed": "a"})")) == "/later: missing");
    CHECK(CallText(table, book, "op", R"({"needed": "a", "later": "b"})").has_value());
    CHECK(book.calls == std::vector<std::string>{"op"});
}

TEST_CASE("[sh-check-unknown-key] a member that is no parameter is refused, its key escaped as a JSON Pointer") {
    Table table;
    table.Add(Info("op", {Param("a", ValueShape::Integer(), false)}), Recorder("op"));
    Notebook book;
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"b": 1})")) == "/b: not a parameter of this operation");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"a/b~c": 1})")) ==
          "/a~1b~0c: not a parameter of this operation");
    // Members in document order: the unknown key before the bad value.
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"x": 1, "a": "y"})")) ==
          "/x: not a parameter of this operation");
}

TEST_CASE("[sh-check-kinds] each kind refuses the other kinds and null") {
    Table table;
    table.Add(Info("op", {Param("b", ValueShape::Boolean(), false), Param("i", ValueShape::Integer(), false),
                          Param("n", ValueShape::Number(), false), Param("s", ValueShape::String(), false),
                          Param("c", ValueShape::Choice({"x"}), false),
                          Param("a", ValueShape::ArrayOf(ValueShape::String()), false)}),
              Recorder("op"));
    Notebook book;
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"b": 1})")) == "/b: not a boolean");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"b": "true"})")) == "/b: not a boolean");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": "1"})")) == "/i: not an integer");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": true})")) == "/i: not an integer");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": 1.5})")) == "/i: not a whole number");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": 1e-1})")) == "/i: not a whole number");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": 9223372036854775808})")) ==
          "/i: beyond the 64-bit integer range");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": 1e19})")) == "/i: beyond the 64-bit integer range");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"n": "1"})")) == "/n: not a number");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"s": 1})")) == "/s: not a string");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"c": 1})")) == "/c: not a string");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"a": "x"})")) == "/a: not an array");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"a": {}})")) == "/a: not an array");
    for (const char* name : {"b", "i", "n", "s", "c", "a"}) {
        const std::string text = std::string("{\"") + name + "\": null}";
        CHECK(InvalidDetail(CallText(table, book, "op", text)) ==
              std::string("/") + name + ": null is not a value (leave the member out)");
    }
    CHECK(book.calls.empty());
}

TEST_CASE("[sh-check-integer] an integer is any whole number within int64, as JSON Schema's integer") {
    Table table;
    std::int64_t seen = 0;
    table.Add(Info("op", {Param("i", ValueShape::Integer())}),
              [&seen](Notebook&, const Shell::Arguments& arguments) -> Table::HandlerResult {
                  seen = arguments.Integer("i");
                  return Shell::Reply{};
              });
    Notebook book;
    const std::initializer_list<std::pair<std::string_view, std::int64_t>> cases = {
        {"5", 5},
        {"5.0", 5},
        {"5e0", 5},
        {"1E3", 1000},
        {"-0", 0},
        {"-0.0", 0},
        {"-9223372036854775808", INT64_MIN},
        {"9223372036854775807", INT64_MAX},
        {"-9.223372036854775808e18", INT64_MIN},
    };
    for (const auto& [text, value] : cases) {
        CAPTURE(text);
        REQUIRE(CallText(table, book, "op", "{\"i\": " + std::string(text) + "}").has_value());
        CHECK(seen == value);
    }
    // 2^63 as a double is just past int64.
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": 9.223372036854775808e18})")) ==
          "/i: beyond the 64-bit integer range");
}

TEST_CASE("[sh-check-bounds] bounds take their ends") {
    Table table;
    table.Add(Info("op", {Param("i", ValueShape::Integer(-2, 3), false), Param("n", ValueShape::Number(-0.5, 1.5), false)}),
              Recorder("op"));
    Notebook book;
    CHECK(CallText(table, book, "op", R"({"i": -2})").has_value());
    CHECK(CallText(table, book, "op", R"({"i": 3})").has_value());
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": -3})")) == "/i: below the minimum -2");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"i": 4})")) == "/i: above the maximum 3");
    CHECK(CallText(table, book, "op", R"({"n": -0.5})").has_value());
    CHECK(CallText(table, book, "op", R"({"n": 1.5})").has_value());
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"n": -0.51})")) == "/n: below the minimum -0.5");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"n": 1.51})")) == "/n: above the maximum 1.5");
    CHECK(book.calls.size() == 4);
}

TEST_CASE("[sh-check-choice] a choice is one of the choices") {
    Table table;
    table.Add(Info("op", {Param("mode", ValueShape::Choice({"add", "sub", "paint"}))}), Recorder("op"));
    Notebook book;
    CHECK(CallText(table, book, "op", R"({"mode": "paint"})").has_value());
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"mode": "Add"})")) == "/mode: not one of add, sub, paint");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"mode": ""})")) == "/mode: not one of add, sub, paint");
}

TEST_CASE("[sh-check-array] item counts and the pointer of a nested item") {
    Table table;
    table.Add(Info("op", {Param("cells", ValueShape::ArrayOf(ValueShape::ArrayOf(ValueShape::Integer(0, 9), 3, 3), 1, 3))}),
              Recorder("op"));
    Notebook book;
    CHECK(CallText(table, book, "op", R"({"cells": [[0, 0, 0]]})").has_value());
    CHECK(CallText(table, book, "op", R"({"cells": [[0, 0, 0], [1, 2, 3], [9, 9, 9]]})").has_value());
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"cells": []})")) == "/cells: fewer than 1 items");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"cells": [[0,0,0],[0,0,0],[0,0,0],[0,0,0]]})")) ==
          "/cells: more than 3 items");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"cells": [[0, 0, 0], [0, 0]]})")) ==
          "/cells/1: fewer than 3 items");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"cells": [[0, 0, 0], [1, 2, 3], [4, 10, 5]]})")) ==
          "/cells/2/1: above the maximum 9");
    CHECK(InvalidDetail(CallText(table, book, "op", R"({"cells": [[0, 0, 0], "x"]})")) == "/cells/1: not an array");
}

// ---- the JSON Schema and the cases it shares with the checks

TEST_CASE("[sh-schema-cases] the schema is as written, and a call takes exactly the cases the schema does") {
    const Json::Document file = Parse(ReadCasesFile());
    const auto root = file.Root().AsObject();
    REQUIRE(root.has_value());
    const Shell::OperationInfo info = CaseOperation();

    const auto schema = Shell::InputSchema(info);
    REQUIRE(schema.has_value());
    CHECK(*schema == Compact(*root->Find("schema")));
    CHECK(Json::Parse(*schema).has_value());

    Table table;
    table.Add(info, Recorder("case.op"));
    Notebook book;
    const auto cases = root->Find("cases")->AsArray();
    REQUIRE(cases.has_value());
    CHECK(cases->Size() >= 30);
    for (const Json::Value entry : *cases) {
        const auto object = *entry.AsObject();
        const Json::Value arguments = *object.Find("arguments");
        const bool fits = *object.Find("fits")->AsBool();
        CAPTURE(Compact(arguments));
        const auto called = table.Call(book, "case.op", arguments);
        CHECK(called.has_value() == fits);
    }
}

TEST_CASE("[sh-schema-empty] an operation without parameters, and text that needs escaping") {
    const auto none = Shell::InputSchema(Info("none"));
    REQUIRE(none.has_value());
    CHECK(*none == R"({"type":"object","properties":{},"additionalProperties":false})");

    Shell::OperationInfo info = Info("quoted", {Param("say", ValueShape::String(), false)});
    info.parameters[0].description = "a \"quoted\"\nline, 日本語";
    const auto quoted = Shell::InputSchema(info);
    REQUIRE(quoted.has_value());
    CHECK(*quoted == "{\"type\":\"object\",\"properties\":{\"say\":{\"type\":\"string\",\"description\":"
                     "\"a \\\"quoted\\\"\\nline, 日本語\"}},\"additionalProperties\":false}");
}

TEST_CASE("[sh-schema-write-failed] a description that is not UTF-8 is WriteFailed") {
    Shell::OperationInfo info = Info("broken", {Param("x", ValueShape::String())});
    info.parameters[0].description = std::string("bad \xff byte");
    const auto schema = Shell::InputSchema(info);
    REQUIRE_FALSE(schema.has_value());
    CHECK(schema.error().code == Shell::ShellFailureCode::WriteFailed);
    CHECK(schema.error().detail.starts_with("NotRepresentable"));
}

// ---- the command line

namespace {

Shell::OperationInfo ImportInfo() {
    return Info("tool.import", {Param("file", ValueShape::String(), true, true),
                                Param("grid", ValueShape::String(), true, true),
                                Param("exclude_layer", ValueShape::ArrayOf(ValueShape::String()), false),
                                Param("cell_size", ValueShape::Number(), false),
                                Param("overwrite", ValueShape::Boolean(), false),
                                Param("size", ValueShape::Integer(), false),
                                Param("from", ValueShape::ArrayOf(ValueShape::Integer(), 3, 3), false),
                                Param("points", ValueShape::ArrayOf(ValueShape::ArrayOf(ValueShape::Integer())), false)});
}

} // namespace

TEST_CASE("[sh-cli-positional] positional parameters take the words in order") {
    const Shell::OperationInfo info = ImportInfo();
    CHECK(WordsOk(info, {"town.gox", "town.json"}) == R"({"file":"town.gox","grid":"town.json"})");
    // Missing ones are left to the call, which names them.
    CHECK(WordsOk(info, {"town.gox"}) == R"({"file":"town.gox"})");
    CHECK(WordsRefused(info, {"a", "b", "c"}) == "\"c\": one word more than it takes");
}

TEST_CASE("[sh-cli-options] options by their dashed name, once each") {
    const Shell::OperationInfo info = ImportInfo();
    CHECK(WordsOk(info, {"--cell-size", "0.25", "a", "b", "--size", "-16"}) ==
          R"({"file":"a","grid":"b","cell_size":0.25,"size":-16})");
    CHECK(WordsRefused(info, {"a", "b", "--cell_size", "1"}) == "--cell_size: not an option it takes");
    CHECK(WordsRefused(info, {"a", "b", "--file", "x"}) == "--file: not an option it takes");
    CHECK(WordsRefused(info, {"a", "b", "--size", "1", "--size", "2"}) == "--size: given twice");
    CHECK(WordsRefused(info, {"a", "b", "--size"}) == "--size: needs a value");
    CHECK(WordsRefused(info, {"a", "b", "--size", "--overwrite"}) == "--size: needs a value");
}

TEST_CASE("[sh-cli-arrays] an array option once per item; an item of scalars comma-separated; a Boolean alone") {
    const Shell::OperationInfo info = ImportInfo();
    CHECK(WordsOk(info, {"a", "b", "--exclude-layer", "ref*", "--exclude-layer", "old?"}) ==
          R"({"file":"a","grid":"b","exclude_layer":["ref*","old?"]})");
    CHECK(WordsOk(info, {"a", "b", "--overwrite"}) == R"({"file":"a","grid":"b","overwrite":true})");
    CHECK(WordsRefused(info, {"a", "b", "--overwrite", "--overwrite"}) == "--overwrite: given twice");
    CHECK(WordsOk(info, {"a", "b", "--points", "0,0,0", "--points", "1,-2,3"}) ==
          R"({"file":"a","grid":"b","points":[[0,0,0],[1,-2,3]]})");
    CHECK(WordsRefused(info, {"a", "b", "--points", "0,x,0"}) == "--points: \"x\" is not a whole decimal number");
    CHECK(WordsRefused(info, {"a", "b", "--points", "0,,0"}) == "--points: \"\" is not a whole decimal number");
    // A fixed-length array of scalars is one item per option, like any other array.
    CHECK(WordsOk(info, {"a", "b", "--from", "1", "--from", "2", "--from", "3"}) ==
          R"({"file":"a","grid":"b","from":[1,2,3]})");

    const Shell::OperationInfo deep =
        Info("deep", {Param("x", ValueShape::ArrayOf(ValueShape::ArrayOf(ValueShape::ArrayOf(ValueShape::Integer()))), false)});
    CHECK(WordsRefused(deep, {"--x", "1"}) == "--x: items of arrays of arrays cannot be written on the command line");
}

TEST_CASE("[sh-cli-numbers] numbers as JSON writes them") {
    const Shell::OperationInfo info = ImportInfo();
    for (const std::string word : {"1.5", "1e3", "+1", "01", "0x10", "", "9223372036854775808x"}) {
        CAPTURE(word);
        CHECK(WordsRefused(info, {"a", "b", "--size", word}) == "--size: \"" + word + "\" is not a whole decimal number");
    }
    for (const std::string word : {"inf", "nan", ".5", "1.", "+0.5", "1,5"}) {
        CAPTURE(word);
        CHECK(WordsRefused(info, {"a", "b", "--cell-size", word}) == "--cell-size: \"" + word + "\" is not a number");
    }
    CHECK(WordsOk(info, {"a", "b", "--cell-size", "-2"}) == R"({"file":"a","grid":"b","cell_size":-2})");
    CHECK(WordsOk(info, {"a", "b", "--cell-size", "5E-1"}) == R"({"file":"a","grid":"b","cell_size":5E-1})");
    // A whole number beyond int64 is written; the call refuses it.
    CHECK(WordsOk(info, {"a", "b", "--size", "9223372036854775808"}) ==
          R"({"file":"a","grid":"b","size":9223372036854775808})");
}

TEST_CASE("[sh-cli-boolean-positional] a positional Boolean is true or false") {
    const Shell::OperationInfo info = Info("b", {Param("on", ValueShape::Boolean(), true, true)});
    CHECK(WordsOk(info, {"true"}) == R"({"on":true})");
    CHECK(WordsOk(info, {"false"}) == R"({"on":false})");
    CHECK(WordsRefused(info, {"yes"}) == "<on>: \"yes\" is not true or false");
}

TEST_CASE("[sh-cli-utf8] a word that is not UTF-8 is refused") {
    const Shell::OperationInfo info = ImportInfo();
    CHECK(WordsRefused(info, {"a", std::string("b\xff")}) == "a word: not UTF-8");
}

TEST_CASE("[sh-cli-call] the command line's arguments go through a call") {
    const Shell::OperationInfo info =
        Info("tool.build", {Param("grid", ValueShape::String(), true, true), Param("map_dir", ValueShape::String(), true, true),
                            Param("size", ValueShape::Integer(16, 2048), false)});
    Table table;
    table.Add(info, [](Notebook& book, const Shell::Arguments& arguments) -> Table::HandlerResult {
        book.calls.push_back(std::string(arguments.String("grid")) + " " + std::string(arguments.String("map_dir")));
        book.total = arguments.Has("size") ? arguments.Integer("size") : 0;
        return Shell::Reply{};
    });
    Notebook book;
    const auto run = [&](std::initializer_list<std::string> words) {
        const std::string json = WordsOk(info, words);
        return CallText(table, book, "tool.build", json);
    };
    REQUIRE(run({"g.json", "maps/a", "--size", "32"}).has_value());
    CHECK(book.calls.back() == "g.json maps/a");
    CHECK(book.total == 32);
    CHECK(InvalidDetail(run({"g.json"})) == "/map_dir: missing");
    CHECK(InvalidDetail(run({"g.json", "m", "--size", "8"})) == "/size: below the minimum 16");
}

TEST_CASE("[sh-usage] the usage line") {
    CHECK(Shell::Usage(ImportInfo()) ==
          "<file> <grid> [--exclude-layer <string>]... [--cell-size <number>] [--overwrite] [--size <integer>] "
          "[--from <integer>]... [--points <integer,...>]...");
    const Shell::OperationInfo info =
        Info("u", {Param("kind", ValueShape::Choice({"a", "b"}), true, true), Param("dir", ValueShape::String(), false, true),
                   Param("at", ValueShape::ArrayOf(ValueShape::ArrayOf(ValueShape::Integer(), 3, 3)), true),
                   Param("level", ValueShape::Integer(), true), Param("on", ValueShape::Boolean(), true)});
    CHECK(Shell::Usage(info) ==
          "<kind> [<dir>] --at <integer,integer,integer> [--at <integer,integer,integer>]... --level <integer> --on");
    CHECK(Shell::Usage(Info("none")).empty());
}

TEST_CASE("[sh-determinism] the same table gives the same bytes") {
    const auto make = [] {
        Table table;
        table.Add(CaseOperation(), Recorder("x"));
        table.Add(ImportInfo(), Recorder("y"));
        return table;
    };
    const Table first = make();
    const Table second = make();
    REQUIRE(first.Infos().size() == second.Infos().size());
    for (std::size_t index = 0; index < first.Infos().size(); ++index) {
        CHECK(first.Infos()[index].name == second.Infos()[index].name);
        CHECK(*Shell::InputSchema(first.Infos()[index]) == *Shell::InputSchema(second.Infos()[index]));
        CHECK(Shell::Usage(first.Infos()[index]) == Shell::Usage(second.Infos()[index]));
    }
    const std::initializer_list<std::string> words = {"a", "b", "--points", "1,2", "--cell-size", "0.5"};
    CHECK(WordsOk(ImportInfo(), words) == WordsOk(ImportInfo(), words));
}
