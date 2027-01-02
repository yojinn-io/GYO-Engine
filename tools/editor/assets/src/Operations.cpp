#include "editor/assets/Operations.hpp"

#include "editor/foundation/Settings.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/CommandLine.hpp"
#include "engine/shell/ObjectText.hpp"

#include <algorithm>
#include <memory>
#include <ostream>
#include <utility>
#include <vector>

namespace editor::assets {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Arguments;
using Shell::Effect;
using Shell::Positional;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

// Lines for people, and the first word of each as a list.
Reply Lines(const std::string_view key, const std::vector<std::pair<std::string, std::string>>& lines) {
    std::string text;
    for (const auto& [first, rest] : lines) text += first + (rest.empty() ? "" : " " + rest) + "\n";
    auto data = Shell::ObjectText([&](Json::Writer& writer) {
        writer.Key(key);
        writer.BeginArray();
        for (const auto& [first, rest] : lines) writer.String(first);
        writer.EndArray();
    });
    if (!data) return Base::Err(Error::Make(ErrorCode::InvalidFormat, "the reply cannot be written", Base::Describe(data.error())));
    return Shell::Reply{std::move(text), std::move(*data)};
}

std::string StringOr(const Arguments& arguments, const std::string_view name) {
    return arguments.Has(name) ? std::string(arguments.String(name)) : std::string();
}

Credit CreditIn(const Arguments& arguments) {
    return {StringOr(arguments, arg::kMadeBy), StringOr(arguments, arg::kLicense), StringOr(arguments, arg::kFrom)};
}

bool IsWrong(const Problems& problems) {
    return std::ranges::any_of(problems, [](const Problem& one) { return one.severity == Severity::Error; });
}

Reply List(Session& session, const Arguments& arguments) {
    const std::string kind = StringOr(arguments, arg::kKind);
    std::vector<std::pair<std::string, std::string>> lines;
    for (const Asset& asset : session.assets.All()) {
        if (kind.empty() || asset.kind->name == kind) lines.emplace_back(asset.id, asset.kind->name + (asset.isPicture ? " picture " : " ") + asset.path);
    }
    return Lines("assets", lines);
}

Reply Uses(Session& session, const Arguments& arguments) {
    const auto asset = session.assets.Find(arguments.String(arg::kAsset));
    if (!asset) return Base::Err(asset.error());
    std::vector<std::pair<std::string, std::string>> lines;
    for (const Use& use : session.assets.UsesOf(asset->id)) lines.emplace_back(use.path, use.member);
    return Lines("uses", lines);
}

Reply Check(Session& session, const Arguments& arguments) {
    session.problems = session.assets.CheckAll(StringOr(arguments, arg::kBase));
    return Shell::Reply{};
}

Reply Import(Session& session, const Arguments& arguments) {
    const std::string_view kind = arguments.String(arg::kKind);
    auto incoming = session.assets.LookAt(kind, std::string(arguments.String(arg::kFile)),
                                          arguments.Has(arg::kName) ? std::optional(std::string(arguments.String(arg::kName))) : std::nullopt);
    if (!incoming) return Base::Err(std::move(incoming).error());
    session.problems = incoming->checked.problems;
    const std::string id = incoming->id;
    std::vector<Incoming> one;
    one.push_back(std::move(*incoming));
    if (auto done = session.assets.Import(kind, std::move(one), CreditIn(arguments)); !done) return Base::Err(std::move(done).error());
    return Lines("assets", {{id, "is in"}});
}

Reply Replace(Session& session, const Arguments& arguments) {
    const auto asset = session.assets.Find(arguments.String(arg::kAsset));
    if (!asset) return Base::Err(asset.error());
    const auto same = session.assets.SameAs(*asset);
    if (!same) return Base::Err(same.error());
    const auto incoming = session.assets.LookAt(*asset, std::string(arguments.String(arg::kFile)));
    if (!incoming) return Base::Err(incoming.error());
    session.problems = incoming->checked.problems;
    if (incoming->checked.model && !IsWrong(session.problems)) {
        const auto newly = NewlyWrong(session.ask, {asset->path, incoming->checked.bytes});
        if (!newly) return Base::Err(newly.error());
        session.problems.insert(session.problems.end(), newly->begin(), newly->end());
        if (IsWrong(session.problems)) return Base::Err(Error::Make(ErrorCode::CannotPlace, "the game would not take it", asset->id));
    }
    const bool withSame = arguments.Has(arg::kSame) && arguments.Boolean(arg::kSame);
    const Credit credit = CreditIn(arguments);
    const auto done = session.assets.Replace(*asset, *incoming, withSame ? *same : std::vector<Asset>(),
                                             credit == Credit{} ? std::nullopt : std::optional(credit));
    if (!done) return Base::Err(done.error());
    std::vector<std::pair<std::string, std::string>> lines{{asset->id, "is replaced"}};
    for (const Asset& one : *same) lines.emplace_back(one.id, withSame ? "is replaced" : "was the same, and stays as it was");
    return Lines("assets", lines);
}

Reply Export(Session& session, const Arguments& arguments) {
    const auto asset = session.assets.Find(arguments.String(arg::kAsset));
    if (!asset) return Base::Err(asset.error());
    const std::string file(arguments.String(arg::kFile));
    if (auto done = session.assets.Export(*asset, file); !done) return Base::Err(std::move(done).error());
    return Lines("files", {{file, "is written"}});
}

Reply Delete(Session& session, const Arguments& arguments) {
    const auto asset = session.assets.Find(arguments.String(arg::kAsset));
    if (!asset) return Base::Err(asset.error());
    if (auto done = session.assets.Remove(*asset); !done) return Base::Err(std::move(done).error());
    return Lines("assets", {{asset->id, "is taken out"}});
}

OperationTable MakeOperations() {
    const auto asset = Positional(std::string(arg::kAsset), "Its id");
    const auto credit = [](const std::string_view name, std::string says) { return Shell::Optional(std::string(name), ValueShape::String(), std::move(says)); };
    const auto license = credit(arg::kLicense, "The license, when someone else made it");
    const auto from = credit(arg::kFrom, "Where it is from, when someone else made it");
    OperationTable table;
    table.Add({std::string(op::kList), "The assets, and the pictures of the models.", {credit(arg::kKind, "Only of this kind of the game's description")}, Effect::ReadOnly}, &List);
    table.Add({std::string(op::kUses), "Where an asset is used, also in a draft.", {asset}, Effect::ReadOnly}, &Uses);
    table.Add({std::string(op::kCheck), "What is wrong with the files of the content.",
               {credit(arg::kBase, "Another content folder: a file that is the same there is left out")}, Effect::ReadOnly}, &Check);
    table.Add({std::string(op::kImport), "Bring a file in as a new asset.",
               {Positional(std::string(arg::kKind), "A kind of the game's description"), Positional(std::string(arg::kFile), "The file"),
                credit(arg::kName, "Its name, or its set's for a kind that is in sets; the file's without it"), Shell::Required(std::string(arg::kMadeBy), ValueShape::String(), "Who made it"),
                license, from},
               Effect::WritesOutside}, &Import);
    table.Add({std::string(op::kReplace), "Put a file in the place of an asset; its id stays. A picture of a model that there is another of already stays as it is.",
               {asset, Positional(std::string(arg::kFile), "The file"),
                Shell::Optional(std::string(arg::kSame), ValueShape::Boolean(), "Also those that are the same now"),
                credit(arg::kMadeBy, "Who made it, when that changes"), license, from},
               Effect::WritesOutside}, &Replace);
    table.Add({std::string(op::kExport), "Copy an asset to a new file outside of the game.", {asset, Positional(std::string(arg::kFile), "The new file")},
               Effect::WritesOutside}, &Export);
    table.Add({std::string(op::kDelete), "Take out an asset nothing uses, and its file.", {asset}, Effect::WritesOutside}, &Delete);
    return table;
}

int Failed(std::ostream& err, const std::string& what, const int status) {
    err << "error: " << what << '\n';
    return status;
}

} // namespace

const OperationTable& Operations() {
    static const OperationTable table = MakeOperations();
    return table;
}

std::string CommandsHelp() {
    std::string text;
    for (const Shell::OperationInfo& info : Operations().Infos()) {
        const std::string words = Shell::Usage(info);
        text += "  gyo_editor " + info.name + " <game folder>" + (words.empty() ? "" : " " + words) + "\n      " + info.description + "\n";
    }
    return text;
}

int RunCommand(const std::span<const std::string> words, const std::string& userFolder, std::ostream& out, std::ostream& err) {
    const Shell::OperationInfo* const info = words.empty() ? nullptr : Operations().Find(words[0]);
    if (info == nullptr || words.size() < 2) return Failed(err, "not a command and a game folder", 2);
    const auto arguments = Shell::ArgumentsFromCommandLine(*info, words.subspan(2));
    if (!arguments) return Failed(err, Base::Describe(arguments.error()), 2);
    auto opened = OpenProject(words[1]);
    if (!opened) return Failed(err, Base::Describe(opened.error()), 3);
    const auto project = std::make_shared<const Project>(std::move(*opened));
    const Workspace workspace(userFolder, project->description.product, project->folder, project->content);
    auto assets = Assets::Open(project, workspace);
    if (!assets) return Failed(err, Base::Describe(assets.error()), 3);
    Session session{std::move(*assets), AskGame(project, workspace)};
    const auto called = Operations().CallText(session, info->name, *arguments);
    if (!called) return Failed(err, Base::Describe(called.error()), 2);
    Print(out, session.problems, AllWords());
    const bool isWrong = IsWrong(session.problems);
    if (!*called) return Failed(err, Base::Describe(called->error()), isWrong ? 5 : 4);
    out << (*called)->text;
    return isWrong ? 5 : 0;
}

} // namespace editor::assets
