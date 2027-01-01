// The editor's window on world_imgui: the records on the left, the record selected on the right, every change through
// the operation table (the window's calls are the command line's and the tests'). imgui_tool_window gives the Product,
// the file dialogs and the close prompt.
#include "item_editor/Gui.hpp"

#include "gui/EditorAccess.hpp"
#include "item_editor/ItemDatabase.hpp"
#include "item_editor/Operations.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/io/path/PathUtils.hpp"
#include "engine/json/Writer.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/shell/ObjectText.hpp"
#include "engine/window/Window.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/DialogWidgets.hpp"
#include "plugins/imgui_tool_window/Dialogs.hpp"
#include "plugins/imgui_tool_window/ImguiToolWindowPlugin.hpp"
#include "plugins/imgui_tool_window/ReplacePrompt.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace item_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace Shell = GYO::Engine::Shell;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace W = GYO::Engine::Window;

enum class DialogPurpose : std::uint8_t {
    Open = 1,
    SaveAs,
    Weapon,
};

// The value of the one field being edited, kept between frames until the field lets go (one change, one undo step).
struct Draft final {
    std::string label;
    std::string text;
    std::array<double, 3> numbers{};
};

// What replaces the database: a new one, or one opened from a file.
struct NewDocument final {};
struct OpenDocument final {
    std::string path;
};
using Replacement = std::variant<NewDocument, OpenDocument>;

// The document World's Resource: the database and what only the window keeps.
struct EditorState final {
    static constexpr bool kInSummary = false;
    ItemDatabase database;
    OperationTable operations = MakeOperationTable();
    TW::DialogBook<DialogPurpose> dialogs;
    std::string status;
    std::string selected;     // the id of the record shown
    std::string weaponFor;    // the record a weapon dialog was asked for
    std::string newId;
    std::string newSlot;
    Draft draft;
    // A replacement of the database (New, or a document chosen to open) and the unsaved prompt's answer to it
    // (imgui_tool_window's CloseGuard).
    TW::ReplacePrompt<Replacement> replace;
    // A replacement asked for from outside the window's menu (gui::RequestReplace), made next frame as the menu's.
    std::optional<Replacement> replaceRequest;
};

template <class Write>
Shell::ShellResult<std::string> ArgumentsOf(Write&& write) {
    return Shell::ObjectText(std::forward<Write>(write));
}

Shell::ShellResult<std::string> NoArguments() {
    return ArgumentsOf([](Json::Writer&) {});
}

Shell::ShellResult<std::string> PathArgument(const std::string_view path) {
    return ArgumentsOf([&](Json::Writer& writer) {
        writer.Key(key::kPath);
        writer.String(path);
    });
}

// The value item.set takes for field: the record's own, after edit changed a copy of it.
template <class Edit>
std::string EditedValue(const ItemFields& item, const Field field, Edit&& edit) {
    ItemFields copy = item;
    edit(copy);
    return FieldText(copy, field);
}

// A text as a JSON value.
std::string JsonText(const std::string_view text) {
    std::string json;
    Json::Writer writer(json);
    writer.String(text);
    static_cast<void>(writer.Finish());
    return json;
}

// A one-line text field, or a few lines high when multiline.
void TextInput(const std::string& label, std::string& text, const bool multiline) {
    constexpr float kLinesHigh = 80.0F;
    if (multiline) {
        ImGui::InputTextMultiline(label.c_str(), &text, ImVec2(-1.0F, kLinesHigh));
    } else {
        ImGui::InputText(label.c_str(), &text);
    }
}

class Window final {
public:
    Window(EditorState& state, TW::DialogTags& tags, K::MessageWriter<W::ShowFileDialog>& dialogs,
           K::MessageWriter<W::WindowCloseRequested>& closes, TW::CloseGuard& guard)
        : s_(state), tags_(tags), dialogs_(dialogs), closes_(closes), guard_(guard) {}

    // An operation on the database; what it said, or why it was refused, is the status line.
    bool Call(const std::string_view name, const Shell::ShellResult<std::string>& arguments) {
        if (!arguments) return Refused(name, Base::Describe(arguments.error()));
        auto called = s_.operations.CallText(s_.database, name, *arguments);
        if (!called) return Refused(name, Base::Describe(called.error()));
        if (!*called) return Refused(name, Base::Describe(called->error()));
        s_.status = (*called)->text;
        while (!s_.status.empty() && s_.status.back() == '\n') s_.status.pop_back();
        return true;
    }

    void Draw() {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar |
                                            ImGuiWindowFlags_NoBringToFrontOnFocus;
        ImGui::Begin("GYO Item Editor", nullptr, kFlags);
        Menu();
        Shortcuts();
        static_cast<void>(TW::DrawDialogWaiting(s_.dialogs));
        const std::string& file = s_.database.File();
        ImGui::Text("%s%s", file.empty() ? "(not saved)" : file.c_str(), s_.database.Unsaved() ? " *" : "");
        ImGui::TextWrapped("%s", s_.status.c_str());
        ImGui::BeginChild("records", ImVec2(300.0F, 0.0F), ImGuiChildFlags_Borders);
        Records();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("record", ImVec2(0.0F, 0.0F), ImGuiChildFlags_Borders);
        Record();
        ImGui::EndChild();
        ImGui::End();
    }

    // An answer to one of this window's dialogs.
    void Answer(const TW::DialogAnswer<DialogPurpose>& answer) {
        if (answer.outcome == W::FileDialogOutcome::Failed) {
            s_.status = "The file dialog could not be shown" + (answer.error.empty() ? std::string() : ": " + answer.error);
        }
        if (answer.outcome != W::FileDialogOutcome::Chosen) {
            if (answer.purpose == DialogPurpose::SaveAs) s_.replace.SaveAsAnswered(guard_, false);
            return;
        }
        switch (answer.purpose) {
        case DialogPurpose::Open: ReplaceDocument(OpenDocument{answer.path}); break;
        case DialogPurpose::SaveAs: {
            const bool saved = Call(op::kSave, PathArgument(answer.path));
            s_.replace.SaveAsAnswered(guard_, saved);
            break;
        }
        case DialogPurpose::Weapon: {
            const ItemFields* item = s_.database.Find(s_.weaponFor);
            if (item == nullptr) break;
            // A file of this machine: item.set holds it as its absolute path.
            SetValue(*item, Field::Weapon, JsonText(answer.path));
            break;
        }
        }
    }

    // The unsaved prompt's turns, each frame: its Save answer saved here (through "save as" when the database has no
    // file), and the replacement it let go on done.
    void Prompt() {
        auto replacement = s_.replace.Turn(guard_, [this]() -> std::optional<bool> {
            if (s_.database.File().empty()) {
                Ask(DialogPurpose::SaveAs);
                return std::nullopt;
            }
            return Call(op::kSave, NoArguments());
        });
        if (replacement) ReplaceNow(*replacement);
    }

    // New or open a document: at once when nothing is unsaved, else after the prompt's answer (Prompt).
    void ReplaceDocument(Replacement replacement) {
        if (auto now = s_.replace.Ask(guard_, std::move(replacement))) ReplaceNow(*now);
    }

private:
    void ReplaceNow(const Replacement& replacement) {
        if (const auto* open = std::get_if<OpenDocument>(&replacement)) {
            Call(op::kOpen, PathArgument(open->path));
        } else {
            Call(op::kNew, NoArguments());
        }
    }

    bool Refused(const std::string_view name, const std::string& why) {
        s_.status = "Refused: " + why;
        Base::Log(Base::LogLevel::Warning, "item_editor", std::string(name) + " refused: " + why);
        return false;
    }

    // item.set with the field's value after edit changed a copy of the record.
    template <class Edit>
    bool Set(const ItemFields& item, const Field field, Edit&& edit) {
        return SetValue(item, field, EditedValue(item, field, std::forward<Edit>(edit)));
    }

    // item.set with value, the field's value as JSON.
    bool SetValue(const ItemFields& item, const Field field, const std::string& value) {
        return Call(op::kSet, ArgumentsOf([&](Json::Writer& writer) {
                        writer.Key(key::kId);
                        writer.String(item.id);
                        writer.Key(key::kField);
                        writer.String(Fields()[static_cast<std::size_t>(field)].name);
                        writer.Key(key::kValue);
                        writer.String(value);
                    }));
    }

    bool OnRecord(const std::string_view name, const std::string_view id) {
        return Call(name, ArgumentsOf([&](Json::Writer& writer) {
                        writer.Key(key::kId);
                        writer.String(id);
                    }));
    }

    bool Move(const std::string_view id, const std::size_t index) {
        return Call(op::kMove, ArgumentsOf([&](Json::Writer& writer) {
                        writer.Key(key::kId);
                        writer.String(id);
                        writer.Key(key::kIndex);
                        writer.Uint(index);
                    }));
    }

    // Removes the element at index of a list field, or moves it to stand at to.
    bool Element(const std::string_view name, const std::string_view id, const std::string_view field,
                 const std::size_t index, const std::optional<std::size_t> to = std::nullopt) {
        return Call(name, ArgumentsOf([&](Json::Writer& writer) {
                        writer.Key(key::kId);
                        writer.String(id);
                        writer.Key(key::kField);
                        writer.String(field);
                        writer.Key(to ? key::kFrom : key::kIndex);
                        writer.Uint(index);
                        if (to) {
                            writer.Key(key::kTo);
                            writer.Uint(*to);
                        }
                    }));
    }

    void Ask(const DialogPurpose purpose) {
        W::ShowFileDialog request;
        request.kind = purpose == DialogPurpose::SaveAs ? W::FileDialogKind::SaveFile : W::FileDialogKind::OpenFile;
        request.filters = {purpose == DialogPurpose::Weapon ? W::FileDialogFilter{"Weapon", {"json"}}
                                                            : W::FileDialogFilter{"Item database", {"json"}}};
        // Where the dialog opens: a weapon's, at the weapon chosen before, else in the document's folder; the document's,
        // at its file (with neither, where the system chooses).
        const ItemFields* item = purpose == DialogPurpose::Weapon ? s_.database.Find(s_.weaponFor) : nullptr;
        if (item != nullptr && item->weapon && !item->brokenWeapon) {
            request.defaultLocation = *item->weapon;
        } else if (purpose == DialogPurpose::Weapon) {
            request.defaultLocation = GYO::Engine::IO::Path::Parent(s_.database.File());
        } else {
            request.defaultLocation = s_.database.File();
        }
        dialogs_.Send(s_.dialogs.Ask(tags_, purpose, std::move(request)));
    }

    void Save() {
        if (s_.database.File().empty()) {
            Ask(DialogPurpose::SaveAs);
            return;
        }
        Call(op::kSave, NoArguments());
    }

    void Menu() {
        if (!ImGui::BeginMenuBar()) return;
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New database")) ReplaceDocument(NewDocument{});
            if (ImGui::MenuItem("Open...", "Ctrl+O")) Ask(DialogPurpose::Open);
            ImGui::Separator();
            if (ImGui::MenuItem("Save", "Ctrl+S")) Save();
            if (ImGui::MenuItem("Save as...")) Ask(DialogPurpose::SaveAs);
            ImGui::Separator();
            // As the window's close button: imgui_tool_window asks first when something is unsaved.
            if (ImGui::MenuItem("Quit")) closes_.Send(W::WindowCloseRequested{});
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, s_.database.CanUndo())) Call(op::kUndo, NoArguments());
            if (ImGui::MenuItem("Redo", "Ctrl+Shift+Z", false, s_.database.CanRedo())) Call(op::kRedo, NoArguments());
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    void Shortcuts() {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.WantTextInput || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) return;
        const bool command = io.KeyCtrl || io.KeySuper;
        if (!command) return;
        if (ImGui::IsKeyPressed(ImGuiKey_S, false)) Save();
        if (ImGui::IsKeyPressed(ImGuiKey_O, false)) Ask(DialogPurpose::Open);
        if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) Call(io.KeyShift ? op::kRedo : op::kUndo, NoArguments());
    }

    // Whether the record's weapon file is not there.
    bool Missing(const std::string_view id) const {
        const std::vector<MissingFile>& missing = s_.database.MissingFiles();
        return std::any_of(missing.begin(), missing.end(), [&](const MissingFile& file) { return file.id == id; });
    }


    void Records() {
        const std::span<const ItemFields> items = s_.database.Items();
        ImGui::Text("%zu records", items.size());
        ImGui::Separator();
        for (std::size_t i = 0; i < items.size(); ++i) {
            const ItemFields& item = items[i];
            ImGui::PushID(item.id.c_str());
            const std::string label = item.id + "  " + item.name +
                                      (item.brokenWeapon ? "  (broken reference)"
                                                                  : (Missing(item.id) ? "  (file not found)" : ""));
            if (ImGui::Selectable(label.c_str(), s_.selected == item.id)) s_.selected = item.id;
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::SetNextItemWidth(-1.0F);
        ImGui::InputText("##new id", &s_.newId);
        if (ImGui::Button("Add")) {
            if (OnRecord(op::kAdd, s_.newId)) s_.selected = s_.newId;
        }
        const ItemFields* selected = s_.database.Find(s_.selected);
        ImGui::BeginDisabled(selected == nullptr);
        ImGui::SameLine();
        if (ImGui::Button("Copy selected")) {
            const std::string from = s_.selected;
            if (Call(op::kAdd, ArgumentsOf([&](Json::Writer& writer) {
                         writer.Key(key::kId);
                         writer.String(s_.newId);
                         writer.Key(key::kFrom);
                         writer.String(from);
                     }))) {
                s_.selected = s_.newId;
            }
        }
        if (ImGui::Button("Up") && selected != nullptr) MoveBy(-1);
        ImGui::SameLine();
        if (ImGui::Button("Down") && selected != nullptr) MoveBy(1);
        ImGui::SameLine();
        if (ImGui::Button("Remove...")) ImGui::OpenPopup("remove");
        ImGui::EndDisabled();
        if (ImGui::BeginPopupModal("remove", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Remove %s?", s_.selected.c_str());
            ImGui::TextUnformatted("What else names its id is not changed:");
            ImGui::TextUnformatted("making the game's data without it is where that shows.");
            if (ImGui::Button("Remove")) {
                OnRecord(op::kRemove, s_.selected);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    void MoveBy(const int step) {
        const std::span<const ItemFields> items = s_.database.Items();
        const auto at = std::find_if(items.begin(), items.end(), [&](const ItemFields& f) { return f.id == s_.selected; });
        if (at == items.end()) return;
        const auto index = static_cast<std::size_t>(at - items.begin());
        if ((step < 0 && index == 0) || (step > 0 && index + 1 >= items.size())) return;
        Move(s_.selected, step < 0 ? index - 1 : index + 1);
    }

    // The value a field's widget edits: the kept draft while that field is being edited, the record's otherwise.
    Draft DraftFor(const std::string& label, const std::string& text, const std::array<double, 3>& numbers = {}) const {
        return s_.draft.label == label ? s_.draft : Draft{label, text, numbers};
    }

    // After the field's widget: keeps the draft while the field is edited, drops it after; true when the field let go
    // with an edit (the draft is to be applied).
    bool Finished(const Draft& draft) {
        const bool done = ImGui::IsItemDeactivatedAfterEdit();
        if (ImGui::IsItemActive()) {
            s_.draft = draft;
        } else if (s_.draft.label == draft.label) {
            s_.draft = Draft{};
        }
        return done;
    }

    // A string field (name, counter, description, caliber): applied when it lets go.
    void TextField(const ItemFields& item, const Field field, std::string ItemFields::*text, const bool multiline = false) {
        const std::string label = item.id + "." + std::string(Fields()[static_cast<std::size_t>(field)].name);
        Draft draft = DraftFor(label, item.*text);
        ImGui::SetNextItemWidth(-1.0F);
        TextInput("##" + label, draft.text, multiline);
        if (Finished(draft)) Set(item, field, [&](ItemFields& copy) { copy.*text = draft.text; });
    }

    void OptionalTextField(const ItemFields& item, const Field field, std::optional<std::string> ItemFields::*text,
                           const bool multiline = false) {
        const std::string label = item.id + "." + std::string(Fields()[static_cast<std::size_t>(field)].name);
        if (bool has = (item.*text).has_value(); ImGui::Checkbox(("##has " + label).c_str(), &has)) {
            Set(item, field, [&](ItemFields& copy) { copy.*text = has ? std::optional<std::string>("") : std::nullopt; });
        }
        if (!(item.*text)) return;
        ImGui::SameLine();
        Draft draft = DraftFor(label, *(item.*text));
        ImGui::SetNextItemWidth(-1.0F);
        TextInput("##" + label, draft.text, multiline);
        if (Finished(draft)) Set(item, field, [&](ItemFields& copy) { copy.*text = draft.text; });
    }

    // Three numbers (ground_size, color) edited as one value. Any number the document takes can be typed: the drag
    // has no range of its own.
    void TripleField(const ItemFields& item, const Field field, const Triple& current, const bool color) {
        const std::string label = item.id + "." + std::string(Fields()[static_cast<std::size_t>(field)].name);
        Draft draft = DraftFor(label, {}, current);
        std::array<double, 3>& numbers = draft.numbers;
        if (color) {
            std::array<float, 3> rgb{static_cast<float>(numbers[0]), static_cast<float>(numbers[1]),
                                     static_cast<float>(numbers[2])};
            if (ImGui::ColorEdit3(("##" + label).c_str(), rgb.data(), ImGuiColorEditFlags_Float)) {
                numbers = {rgb[0], rgb[1], rgb[2]};
            }
        } else {
            ImGui::DragScalarN(("##" + label).c_str(), ImGuiDataType_Double, numbers.data(), 3, 0.01F, nullptr, nullptr,
                               "%.3f");
        }
        if (Finished(draft)) {
            Set(item, field, [&](ItemFields& copy) {
                if (color) {
                    copy.color = numbers;
                } else {
                    copy.groundSize = numbers;
                }
            });
        }
    }

    void Record() {
        const ItemFields* found = s_.database.Find(s_.selected);
        if (found == nullptr) {
            ImGui::TextDisabled("Select a record.");
            return;
        }
        // Each call below may change the database: the record is copied first.
        const ItemFields item = *found;
        ImGui::Text("%s", item.id.c_str());
        ImGui::SeparatorText("Text");
        ImGui::TextUnformatted("Name");
        TextField(item, Field::Name, &ItemFields::name);
        ImGui::TextUnformatted("Counter");
        OptionalTextField(item, Field::Counter, &ItemFields::counter);
        ImGui::TextUnformatted("Description");
        OptionalTextField(item, Field::Description, &ItemFields::description, true);

        ImGui::SeparatorText("Look");
        ImGui::TextUnformatted("Ground size (m)");
        TripleField(item, Field::GroundSize, item.groundSize, false);
        ImGui::TextUnformatted("Color");
        if (bool has = item.color.has_value(); ImGui::Checkbox("##has color", &has)) {
            Set(item, Field::Color, [&](ItemFields& copy) { copy.color = has ? std::optional<Triple>(Triple{1.0, 1.0, 1.0}) : std::nullopt; });
        }
        if (item.color) {
            ImGui::SameLine();
            TripleField(item, Field::Color, *item.color, true);
        }
        Weapon(item);

        ImGui::SeparatorText("Numbers");
        ImGui::TextUnformatted("Stack");
        if (bool has = item.stack.has_value(); ImGui::Checkbox("##has stack", &has)) {
            Set(item, Field::Stack, [&](ItemFields& copy) { copy.stack = has ? std::optional<std::uint64_t>(1) : std::nullopt; });
        }
        if (item.stack) {
            ImGui::SameLine();
            const std::string label = item.id + ".stack";
            Draft draft = DraftFor(label, std::to_string(*item.stack));
            ImGui::SetNextItemWidth(160.0F);
            ImGui::InputText(("##" + label).c_str(), &draft.text);
            // The text is the value's JSON: what is not a whole number is refused by item.set.
            if (Finished(draft)) {
                Call(op::kSet, ArgumentsOf([&](Json::Writer& writer) {
                         writer.Key(key::kId);
                         writer.String(item.id);
                         writer.Key(key::kField);
                         writer.String(Fields()[static_cast<std::size_t>(Field::Stack)].name);
                         writer.Key(key::kValue);
                         writer.String(draft.text);
                     }));
            }
        }
        ImGui::TextUnformatted("Caliber");
        OptionalTextField(item, Field::Caliber, &ItemFields::caliber);

        Slots(item);
        Container(item);
    }

    void Weapon(const ItemFields& item) {
        ImGui::TextUnformatted("Weapon file");
        if (!item.weapon) {
            ImGui::TextDisabled("(none)");
        } else {
            // As the document writes it; a broken reference as it was read, with why; a weapon it cannot write (another
            // drive) by its host path, marked.
            const auto reference = s_.database.WeaponReference(item.id);
            const std::string shown = reference ? *reference : *item.weapon;
            if (item.brokenWeapon) {
                ImGui::TextColored(ImVec4(1.0F, 0.4F, 0.4F, 1.0F), "%s (names no file: %s)", shown.c_str(),
                                   item.brokenWeapon->c_str());
            } else if (!reference) {
                ImGui::TextColored(ImVec4(1.0F, 0.4F, 0.4F, 1.0F), "%s (no path from the document's folder)", shown.c_str());
            } else if (Missing(item.id)) {
                ImGui::TextColored(ImVec4(1.0F, 0.7F, 0.3F, 1.0F), "%s (not found)", shown.c_str());
            } else {
                ImGui::TextUnformatted(shown.c_str());
            }
        }
        if (ImGui::Button("Choose...")) {
            s_.weaponFor = item.id;
            Ask(DialogPurpose::Weapon);
        }
        if (item.weapon) {
            ImGui::SameLine();
            if (ImGui::Button("No weapon")) Set(item, Field::Weapon, [](ItemFields& copy) { copy.weapon.reset(); });
        }
    }

    void Slots(const ItemFields& item) {
        ImGui::SeparatorText("Slots it fits");
        for (std::size_t i = 0; i < item.slots.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            const std::string label = item.id + ".slots." + std::to_string(i);
            Draft draft = DraftFor(label, item.slots[i]);
            ImGui::SetNextItemWidth(200.0F);
            ImGui::InputText("##slot", &draft.text);
            if (Finished(draft)) Set(item, Field::Slots, [&](ItemFields& copy) { copy.slots[i] = draft.text; });
            ListButtons(item.id, "slots", i, item.slots.size());
            ImGui::PopID();
        }
        ImGui::SetNextItemWidth(200.0F);
        ImGui::InputText("##new slot", &s_.newSlot);
        ImGui::SameLine();
        if (ImGui::Button("Add slot")) Set(item, Field::Slots, [&](ItemFields& copy) { copy.slots.push_back(s_.newSlot); });
    }

    void Container(const ItemFields& item) {
        ImGui::SeparatorText("Container");
        if (bool has = item.container.has_value(); ImGui::Checkbox("It holds other items", &has)) {
            Set(item, Field::Container, [&](ItemFields& copy) {
                copy.container = has ? std::optional<std::vector<ContainerSlot>>(std::in_place) : std::nullopt;
            });
        }
        if (!item.container) return;
        const std::vector<ContainerSlot>& container = *item.container;
        for (std::size_t i = 0; i < container.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            for (const bool kind : {false, true}) {
                const std::string label = item.id + ".container." + std::to_string(i) + (kind ? ".kind" : ".name");
                Draft draft = DraftFor(label, kind ? container[i].kind : container[i].name);
                ImGui::SetNextItemWidth(160.0F);
                ImGui::InputText(kind ? "##kind" : "##name", &draft.text);
                if (Finished(draft)) {
                    Set(item, Field::Container, [&](ItemFields& copy) {
                        ContainerSlot& slot = (*copy.container)[i];
                        (kind ? slot.kind : slot.name) = draft.text;
                    });
                }
                ImGui::SameLine();
            }
            ListButtons(item.id, "container", i, container.size());
            ImGui::PopID();
        }
        if (ImGui::Button("Add container slot")) {
            Set(item, Field::Container, [&](ItemFields& copy) {
                copy.container->push_back(ContainerSlot{"slot_" + std::to_string(container.size() + 1), {}});
            });
        }
    }

    // Up, down and remove for element index of a list field of size elements.
    void ListButtons(const std::string& id, const std::string_view field, const std::size_t index, const std::size_t size) {
        ImGui::SameLine();
        ImGui::BeginDisabled(index == 0);
        if (ImGui::ArrowButton("##up", ImGuiDir_Up)) Element(op::kMoveElement, id, field, index, index - 1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(index + 1 >= size);
        if (ImGui::ArrowButton("##down", ImGuiDir_Down)) Element(op::kMoveElement, id, field, index, index + 1);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::SmallButton("x")) Element(op::kRemoveElement, id, field, index);
    }

    EditorState& s_;
    TW::DialogTags& tags_;
    K::MessageWriter<W::ShowFileDialog>& dialogs_;
    K::MessageWriter<W::WindowCloseRequested>& closes_;
    TW::CloseGuard& guard_;
};

K::SystemResult EditorUi(K::ResMut<EditorState> state, K::MessageReader<W::FileDialogResult> answers,
                         K::MessageWriter<W::ShowFileDialog> dialogs, K::ResMut<TW::DialogTags> tags,
                         K::MessageWriter<W::WindowCloseRequested> closes, K::ResMut<TW::CloseGuard> guard) {
    EditorState& s = state.Get();
    TW::CloseGuard& g = guard.Get();
    s.replace.Begin(g, s.database.Unsaved());
    Window window(s, tags.Get(), dialogs, closes, g);
    for (const W::FileDialogResult* result : answers.Read()) {
        if (const auto answer = s.dialogs.Take(*result)) window.Answer(*answer);
    }
    if (s.replaceRequest) window.ReplaceDocument(std::exchange(s.replaceRequest, std::nullopt).value());
    window.Prompt();
    window.Draw();
    s.replace.End(g, s.database.Unsaved());
    return {};
}

K::SystemOptions InUpdate(std::string name) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    // The close prompt sees this frame's unsaved state.
    mount.before = {TW::ClosePromptSystem{}};
    options.mounts.push_back(std::move(mount));
    return options;
}

} // namespace

ItemDatabase* gui::DatabaseOf(K::World& world) {
    EditorState* state = world.ResourceMut<EditorState>();
    return state != nullptr ? &state->database : nullptr;
}

void gui::RequestReplace(K::World& world, std::optional<std::string> path) {
    if (EditorState* state = world.ResourceMut<EditorState>()) {
        state->replaceRequest = path ? Replacement{OpenDocument{std::move(*path)}} : Replacement{NewDocument{}};
    }
}

O::ProductDescription DescribeEditor(const std::string& file, const bool windowed) {
    TW::ToolProductOptions toolWindow;
    toolWindow.name = "item_editor";
    toolWindow.title = "GYO Item Editor";
    toolWindow.size = {1200, 820};
    toolWindow.settingsApplication = "item_editor";
    toolWindow.closeMessage = "The item database has changes that are not saved.";
    if (windowed) {
        toolWindow.documentBackend = {"sdl_window"};
        toolWindow.renderBackend = {"sdl_gpu"};
    }
    toolWindow.documentBuild = [file](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Resource<EditorState>({.name = "item_editor.EditorState"});
        r.AddSystem<&EditorUi>(InUpdate("item_editor.EditorUi"));
        setup.Prepare([file](K::World& w) -> Base::Result<void, O::OrchestrationError> {
            EditorState state;
            state.status = "No document: File > Open, or edit a new one and Save as.";
            if (!file.empty()) {
                if (const auto arguments = PathArgument(file); arguments) {
                    auto opened = state.operations.CallText(state.database, op::kOpen, *arguments);
                    if (!opened) {
                        state.status = "Refused: " + Base::Describe(opened.error());
                    } else if (!*opened) {
                        state.status = "Refused: " + Base::Describe(opened->error());
                    } else {
                        state.status = (*opened)->text;
                    }
                }
                if (!state.database.Items().empty()) state.selected = state.database.Items().front().id;
            }
            w.SetResource(std::move(state));
            return {};
        });
    };
    return TW::DescribeToolProduct(toolWindow);
}

} // namespace item_editor
