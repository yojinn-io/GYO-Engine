#pragma once

#include "editor/data/Records.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "editor/foundation/gui/Look.hpp"

#include <string>
#include <vector>

// The records of a kind side by side, whatever kind it is: a row each, and a column for every number and yes-or-no they have
// one of, to sort by and to change in its place. Which columns are shown Dear ImGui keeps, as it does the sorting.
namespace editor::data::gui {

class RecordTable final {
public:
    struct Column final {
        std::string member; // "rules.magazine.capacity"
        const Field* field;
    };
    // Also those in groups, not those in a list. None: such a table would only have names.
    [[nodiscard]] static std::vector<Column> ColumnsOf(const RecordKind& kind);

    struct Shown final {
        const RecordKind& kind;
        const Records& now;
        const Records& saved;
        const Problems& problems;
        bool isEdited = false; // a value is being typed or dragged: its row stays where it is
    };
    // Entries of the records now.
    struct Asked final {
        const Entry* goesTo = nullptr; // its name was clicked
        const Entry* edited = nullptr;
        editor::gui::FieldEdits edits{};
    };
    [[nodiscard]] Asked Draw(const editor::gui::Speech& speech, const Shown& shown);

private:
    void Sort(const Shown& shown, const std::vector<Column>& columns);

    std::vector<std::string> order_; // the paths, as they were sorted last
};

} // namespace editor::data::gui
