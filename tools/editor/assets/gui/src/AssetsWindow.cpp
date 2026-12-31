#include "editor/assets/gui/AssetsWindow.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/gui/Icons.hpp"

#include "engine/audio/AudioFormat.hpp"
#include "engine/base/Error.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <map>
#include <ranges>

namespace editor::assets::gui {
namespace {

namespace Base = GYO::Engine::Base;
namespace Gui = editor::gui;
namespace Model = GYO::Engine::Model;
namespace color = editor::gui::color;

constexpr float kThumbnail = 28;
constexpr int kThumbnailPixels = 64;
constexpr float kReplacingWidth = 520;
constexpr float kAboveFoot = 24;
constexpr float kModels = 180;

std::string FileNameOf(const std::string_view path) { return std::string(path.substr(path.find_last_of("/\\") + 1)); }

std::string StemOf(const std::string_view path) {
    const std::string name = FileNameOf(path);
    return name.substr(0, name.find_last_of('.'));
}

std::string Number(const std::size_t count) { return std::to_string(count); }

bool IsWrong(const Problems& problems) {
    return std::ranges::any_of(problems, [](const Problem& one) { return one.severity == Severity::Error; });
}

// What new ones are brought in of here.
bool TakesNew(const AssetKind& kind) { return kind.canAdd && kind.holds == AssetHolds::Sound; }

void DrawSaid(const Gui::Speech& speech, const Problems& problems) {
    for (const Problem& one : problems) Gui::ColoredWrapped(Gui::ColorOf(one.severity), one.Message(speech.words, speech.language));
}

Subject PictureIn(const std::string_view bytes) {
    auto picture = ReadPicture(bytes);
    return picture ? Subject{.picture = std::move(*picture)} : Subject{.unread = Base::Describe(picture.error())};
}

Subject SoundIn(const std::string_view bytes) {
    auto sound = ReadSound(bytes);
    return sound ? Subject{.sound = std::move(*sound)} : Subject{.unread = Base::Describe(sound.error())};
}

} // namespace

std::optional<Credit> AssetsWindow::Maker::Written() const {
    if (who == Who::AsBefore) return std::nullopt;
    if (who == Who::Mine) return mine.empty() ? std::nullopt : std::optional(Credit{mine, {}, {}});
    return another.IsWhole() && !another.license.empty() ? std::optional(another) : std::nullopt;
}

AssetsWindow::AssetsWindow(Assets assets, std::shared_ptr<const Project> project, Elsewhere elsewhere, std::string author)
    : assets_(std::move(assets)), project_(std::move(project)), elsewhere_(std::move(elsewhere)), author_(std::move(author)),
      problems_(assets_.Check()), preview_(project_->player) {
    // The first of the first there is.
    for (const Holds holds : {Holds::Model, Holds::Clips, Holds::Picture, Holds::Sound}) {
        const auto first = std::ranges::find(assets_.All(), holds, &HeldBy);
        if (first == assets_.All().end()) continue;
        holds_ = holds;
        Look(first->id);
        return;
    }
    holds_ = Holds::Sound;
}

Result<AssetsWindow> AssetsWindow::Open(std::shared_ptr<const Project> project, Workspace workspace, Elsewhere elsewhere, std::string author) {
    auto assets = Assets::Open(project, std::move(workspace));
    if (!assets) return Base::Err(std::move(assets).error());
    return AssetsWindow(std::move(*assets), std::move(project), std::move(elsewhere), std::move(author));
}

AssetsWindow::Holds AssetsWindow::HeldBy(const Asset& asset) {
    if (asset.isPicture) return Holds::Picture;
    if (asset.kind->holds == AssetHolds::Model) return Holds::Model;
    return asset.kind->holds == AssetHolds::Clips ? Holds::Clips : Holds::Sound;
}

// ---- what is looked at

Subject AssetsWindow::Read(const Asset& asset) {
    if (HeldBy(asset) == Holds::Clips) return ReadClip(asset);
    const auto bytes = assets_.BytesOf(asset);
    if (!bytes) return {.unread = Base::Describe(bytes.error())};
    if (HeldBy(asset) == Holds::Picture) return PictureIn(*bytes);
    if (HeldBy(asset) == Holds::Sound) return SoundIn(*bytes);
    auto model = ReadModel(*bytes, asset.path);
    if (!model) return {.unread = Base::Describe(model.error())};
    Subject subject;
    std::map<std::string, Gui::ImageRef> read; // several materials may have one
    for (const std::string& path : model->pictures) {
        const auto [at, isNew] = read.try_emplace(path);
        const auto picture = std::ranges::find(assets_.All(), path, &Asset::path);
        if (isNew && picture != assets_.All().end()) at->second = Read(*picture).picture;
        subject.images.push_back(at->second);
    }
    subject.model = std::move(*model);
    return subject;
}

Subject AssetsWindow::ReadClip(const Asset& asset) {
    const auto bytes = assets_.BytesOf(asset);
    auto clips = bytes ? ReadClips(*bytes) : Result<std::shared_ptr<const Model::ModelData>>(Base::Err(bytes.error()));
    if (!clips) return {.unread = Base::Describe(clips.error())};
    if (clip_ >= (*clips)->clips.size()) clip_ = 0;
    Subject subject{.clips = std::move(*clips), .clip = clip_};
    on_.clear();
    for (const std::string& kind : asset.kind->moves) {
        On on;
        std::vector<Moved> fitting;
        const std::string key = kind + "/" + asset.owner;
        for (const Asset& one : assets_.All()) {
            if (one.isPicture || one.kind->name != kind || (!one.owner.empty() && !asset.owner.empty() && one.owner != asset.owner)) continue;
            auto [read, isNew] = read_.try_emplace(one.id);
            if (isNew) read->second = Read(one);
            if (!read->second.model) continue;
            auto clip = ClipOn(*subject.clips, subject.clips->clips[clip_], *read->second.model->model);
            if (!clip) continue;
            on.models.push_back(one.id);
            fitting.push_back({*read->second.model, read->second.images, std::move(*clip)});
        }
        if (!fitting.empty()) {
            const auto chosen = onto_.find(key);
            const auto at = chosen == onto_.end() ? on.models.begin() : std::ranges::find(on.models, chosen->second);
            const std::size_t which = at == on.models.end() ? 0 : static_cast<std::size_t>(at - on.models.begin());
            on.shown = on.models[which];
            subject.moved.push_back(std::move(fitting[which]));
        }
        on_.push_back(std::move(on));
    }
    return subject;
}

void AssetsWindow::HearMoments() {
    if (!preview_.Now().clips) return;
    const Asset asset = *assets_.Find(shown_);
    std::vector<Strip> strips;
    if (asset.kind->markers) {
        SoundingTexts texts;
        const auto textAt = [&](const std::string& path) {
            auto text = ReadTextIfPresent(project_->PathOf(path));
            return text ? std::move(*text) : std::nullopt;
        };
        const std::string markers = PlaceOf(asset.kind->markers->place, asset.owner, {}, {}).path;
        texts.markers = textAt(markers);
        if (const auto files = project_->description.SoundingWith(markers)) texts.sounds = textAt(files->sounds.path);
        std::vector<std::string> named;
        for (const Use& use : uses_) named.push_back(use.member);
        for (Moment& moment : MomentsOf(*asset.kind, texts, asset.id, Clip().name, named)) {
            Strip strip{.moment = std::move(moment)};
            if (const auto& sound = strip.moment.sound) {
                const auto of = assets_.Find(sound->id);
                strip.name = of ? StemOf(of->path) : sound->id;
                if (of) strip.sound = Read(*of).sound;
                strip.gain = static_cast<float>(std::clamp(sound->gain * elsewhere_.volumeOf(sound->group).value_or(0), 0.0, static_cast<double>(GYO::Engine::Audio::kMaxGain)));
            }
            strips.push_back(std::move(strip));
        }
    }
    timeline_.Set(std::move(strips));
}

void AssetsWindow::Look(const std::string& id) {
    const auto asset = assets_.Find(id);
    const bool isSame = shown_ == id;
    shown_ = asset ? id : std::string();
    replacing_.reset();
    if (!isSame) clip_ = 0;
    preview_.Show(asset ? Read(*asset) : Subject{}, isSame);
    if (preview_.Now().clips) timeline_.Show(StemOf(asset->path), Clip().duration, isSame);
    FindUses();
    HearMoments();
}

void AssetsWindow::FindUses() {
    models_.clear();
    uses_.clear();
    const auto asset = assets_.Find(shown_);
    if (!asset) return;
    uses_ = assets_.UsesOf(shown_, elsewhere_.open());
    if (!asset->isPicture) return;
    for (const Asset& one : assets_.All()) {
        if (one.isPicture || one.kind != asset->kind || one.owner != asset->owner) continue;
        const auto bytes = assets_.BytesOf(one);
        const auto model = bytes ? ReadModel(*bytes, one.path) : Result<ShownModel>(Base::Err(bytes.error()));
        if (model && std::ranges::find(model->pictures, asset->path) != model->pictures.end()) models_.push_back(one);
    }
}

void AssetsWindow::Changed() {
    notDone_.clear();
    read_.clear();
    problems_ = assets_.Check();
    Look(shown_);
}

void AssetsWindow::LookAgain() {
    problems_ = assets_.Check();
    FindUses();
    HearMoments();
}

Result<void> AssetsWindow::Follow(std::shared_ptr<const Project> project) {
    if (auto followed = assets_.Follow(project); !followed) return followed;
    project_ = std::move(project);
    if (importing_ && std::ranges::find(project_->description.assets, importing_->kind, &AssetKind::name) == project_->description.assets.end()) importing_.reset();
    if (replacing_ || importing_) LookAgain();
    else Changed();
    return {};
}

bool AssetsWindow::Done(const Result<void>& result) {
    notDone_ = result ? std::string() : Base::Describe(result.error());
    return result.has_value();
}

void AssetsWindow::Step(Result<void> (Assets::*step)(std::span<const Candidate>)) {
    if (Done((assets_.*step)(elsewhere_.open()))) Changed();
}

bool AssetsWindow::GoTo(const std::string_view idOrPath) {
    const auto found = std::ranges::find_if(assets_.All(), [&](const Asset& one) { return one.id == idOrPath || one.path == idOrPath; });
    if (found != assets_.All().end()) {
        importing_.reset();
        notDone_.clear();
        filter_.clear();
        reveal_ = true;
        holds_ = HeldBy(*found);
        Look(std::string(found->id));
        return true;
    }
    const std::string path(idOrPath);
    if (std::ranges::find(problems_, path, &Problem::path) == problems_.end()) return false;
    const auto kind = std::ranges::find_if(project_->description.assets, [&](const AssetKind& one) { return TakesNew(one) && OwnerIn(one.place.path, path); });
    if (kind == project_->description.assets.end()) return false;
    importing_.reset();
    Add(kind->name, project_->PathOf(path));
    return true;
}

// ---- bringing in, and exchanging

void AssetsWindow::Give(const Wish& wish, const std::string& file) {
    notDone_.clear();
    if (wish.to == Wish::To::Import) return Add(wish.of, file);
    const auto asset = assets_.Find(wish.of);
    if (!asset) {
        notDone_ = Base::Describe(asset.error());
    } else if (wish.to == Wish::To::Export) {
        Done(assets_.Export(*asset, file, true)); // the system's window has asked about one that is there
    } else {
        BeginReplace(*asset, file);
    }
}

void AssetsWindow::Add(const std::string& kind, const std::string& file) {
    auto incoming = assets_.LookAt(kind, file);
    if (!incoming) {
        notDone_ = Base::Describe(incoming.error());
        return;
    }
    replacing_.reset();
    if (!importing_) importing_ = Importing{.kind = kind, .rows = {}, .maker = {.mine = author_}};
    importing_->rows.push_back({file, StemOf(file), std::move(*incoming)});
    importing_->shown = importing_->rows.size() - 1;
    ShowRow();
}

void AssetsWindow::LookAgainAt(Row& row) {
    if (auto incoming = assets_.LookAt(importing_->kind, row.file, row.name)) row.incoming = std::move(*incoming);
    else notDone_ = Base::Describe(incoming.error());
}

void AssetsWindow::ShowRow() {
    const std::string& bytes = importing_->rows[importing_->shown].incoming.checked.bytes;
    preview_.Show(bytes.empty() ? Subject{} : SoundIn(bytes)); // what is wrong with it is said beside it
}

Problems AssetsWindow::WrongWith(const Importing& importing, const std::size_t row) const {
    const Row& one = importing.rows[row];
    Problems wrong = one.incoming.checked.problems;
    for (std::size_t other = 0; other < importing.rows.size(); ++other) {
        const Row& against = importing.rows[other];
        if (other == row || one.incoming.path.empty() || LowerCase(against.incoming.path) != LowerCase(one.incoming.path)) continue;
        wrong.push_back({.path = one.incoming.path,
                         .message = Phrase{"asset.name_twice", {{"file", FileNameOf(one.file)}, {"other", FileNameOf(against.file)}, {"name", StemOf(one.incoming.path)}}}});
    }
    return wrong;
}

void AssetsWindow::BeginReplace(const Asset& asset, std::string file) {
    auto incoming = assets_.LookAt(asset, file);
    if (!incoming) {
        notDone_ = Base::Describe(incoming.error());
        return;
    }
    auto same = assets_.SameAs(asset);
    if (!same) {
        notDone_ = Base::Describe(same.error());
        return;
    }
    // From a model its picture is exchanged while the model is seen.
    const auto& on = preview_.Now().model;
    if (shown_ != asset.id && !(on && std::ranges::find(on->pictures, asset.path) != on->pictures.end())) Look(asset.id);
    // Another file for it leaves what was filled in.
    const bool isAgain = replacing_ && replacing_->asset.id == asset.id;
    const Maker maker = isAgain ? replacing_->maker : Maker{.who = assets_.CreditOf(asset.id) ? Maker::Who::AsBefore : Maker::Who::Mine, .mine = author_};
    replacing_ = Replacing{project_, asset, std::move(file), std::move(*incoming), std::move(*same), !isAgain || replacing_->alsoSame, maker};
    ShowReplaced();
}

void AssetsWindow::ShowReplaced() {
    const std::string& bytes = replacing_->incoming.checked.bytes;
    if (bytes.empty()) return preview_.Compare(std::nullopt);
    if (!replacing_->asset.isPicture) return preview_.Compare(SoundIn(bytes));
    const Subject picture = PictureIn(bytes);
    if (!picture.picture || !preview_.Now().model) return preview_.Compare(picture);
    Subject after = preview_.Now();
    for (std::size_t at = 0; at < after.images.size(); ++at) {
        const std::string& path = after.model->pictures[at];
        const bool isSame = replacing_->alsoSame && std::ranges::find(replacing_->same, path, &Asset::path) != replacing_->same.end();
        if (path == replacing_->asset.path || isSame) after.images[at] = picture.picture;
    }
    preview_.Compare(std::move(after));
}

// ---- the list

void AssetsWindow::DrawList(const Gui::Speech& speech) {
    if (importing_) return DrawImported(speech);
    Gui::Icon("search", ImGui::GetFrameHeight());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", speech("asset.filter").c_str(), &filter_);
    DrawKinds(speech);
    const auto takesNew = std::ranges::any_of(project_->description.assets, TakesNew);
    const float foot = takesNew ? ImGui::GetFrameHeightWithSpacing() : 0;
    std::string wanted;
    if (ImGui::BeginChild("names", {0, -foot})) {
        // By the sets they are in; what is in none by its kind.
        std::vector<std::pair<std::string, std::vector<const Asset*>>> groups;
        for (const Asset& one : assets_.All()) {
            if (HeldBy(one) != holds_ || !(Gui::Contains(StemOf(one.path), filter_) || Gui::Contains(one.owner, filter_) || Gui::Contains(speech(one.kind->label), filter_))) continue;
            const std::string name = one.owner.empty() ? speech(one.kind->label) : one.owner;
            auto group = std::ranges::find(groups, name, &std::pair<std::string, std::vector<const Asset*>>::first);
            if (group == groups.end()) group = groups.insert(groups.end(), {name, {}});
            group->second.push_back(&one);
        }
        if (groups.empty()) Gui::ColoredWrapped(color::kMuted, speech("asset.none"));
        for (const auto& [name, group] : groups) {
            const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
            const bool hasShown = std::ranges::any_of(group, [&](const Asset* const one) { return one->id == shown_; });
            if (!filter_.empty() || (reveal_ && hasShown)) ImGui::SetNextItemOpen(true);
            const bool open = ImGui::TreeNodeEx((name + "###group_" + name).c_str(), ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen);
            ImGui::SameLine(right - ImGui::CalcTextSize(Number(group.size()).c_str()).x);
            Gui::Colored(color::kMuted, Number(group.size()));
            if (!open) continue;
            for (const Asset* const one : group) {
                if (ImGui::Selectable((Gui::Shortened(StemOf(one->path), ImGui::GetContentRegionAvail().x) + "###" + one->id).c_str(), one->id == shown_)) wanted = one->id;
                if (reveal_ && one->id == shown_) ImGui::SetScrollHereY();
                if (one->owner.empty()) continue;
                ImGui::SameLine();
                Gui::Colored(color::kMuted, Gui::Shortened(speech(one->kind->label), ImGui::GetContentRegionAvail().x));
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s\n%s", speech(one->kind->label).c_str(), one->path.c_str());
            }
            ImGui::TreePop();
        }
        reveal_ = false;
    }
    ImGui::EndChild();
    if (takesNew) {
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("###import", speech("asset.import").c_str())) {
            for (const AssetKind& kind : project_->description.assets) {
                if (TakesNew(kind) && ImGui::Selectable((speech(kind.label) + "###" + kind.name).c_str())) wish_ = Wish{Wish::To::Import, kind.name, "wav", {}};
            }
            ImGui::EndCombo();
        }
    }
    if (wanted.empty()) return;
    notDone_.clear();
    Look(wanted);
}

void AssetsWindow::DrawKinds(const Gui::Speech& speech) {
    bool isFirst = true;
    for (const auto& [holds, word] : {std::pair{Holds::Model, "asset.models"}, std::pair{Holds::Clips, "asset.clips"}, std::pair{Holds::Picture, "asset.pictures"}, std::pair{Holds::Sound, "asset.sounds"}}) {
        const bool isAny = std::ranges::any_of(project_->description.assets, [&, held = holds](const AssetKind& kind) {
            return held == Holds::Picture ? kind.pictures.has_value() : kind.holds == (held == Holds::Model ? AssetHolds::Model : held == Holds::Clips ? AssetHolds::Clips : AssetHolds::Sound);
        });
        if (!isAny) continue;
        const std::string text = speech(word);
        if (!std::exchange(isFirst, false)) Gui::BesideIfRoom(text);
        if (Gui::ChoiceButton(text + "###" + word, holds_ == holds, color::kOrange)) holds_ = holds;
    }
}

void AssetsWindow::DrawImported(const Gui::Speech& speech) {
    Importing& importing = *importing_;
    Gui::Title(speech("asset.import"));
    std::vector<std::size_t> good;
    for (std::size_t at = 0; at < importing.rows.size(); ++at) {
        const Problems wrong = WrongWith(importing, at);
        if (!IsWrong(wrong)) good.push_back(at);
        const bool pressed = ImGui::Selectable((Gui::Shortened(FileNameOf(importing.rows[at].file), ImGui::GetContentRegionAvail().x) + "###row" + Number(at)).c_str(), at == importing.shown);
        Gui::Colored(wrong.empty() ? color::kGreen : IsWrong(wrong) ? color::kError : color::kWarning,
                     speech(wrong.empty() ? "asset.row_good" : IsWrong(wrong) ? "asset.row_wrong" : "asset.row_warned"));
        if (!pressed || importing.shown == at) continue;
        importing.shown = at;
        ShowRow();
    }
    if (ImGui::Button((speech("asset.import_more") + "###more").c_str())) wish_ = Wish{Wish::To::Import, importing.kind, "wav", {}};
    if (importing.rows.size() > 1) {
        const std::string text = speech("asset.leave_out");
        Gui::BesideIfRoom(text);
        if (ImGui::Button((text + "###leave_out").c_str())) {
            importing.rows.erase(importing.rows.begin() + static_cast<std::ptrdiff_t>(importing.shown));
            importing.shown = 0;
            ShowRow();
            return;
        }
    }
    ImGui::Separator();
    DrawNotDone(speech);
    const auto credit = importing.maker.Written();
    if (!credit && !good.empty()) Gui::ColoredWrapped(color::kMuted, speech("asset.maker_needed"));
    ImGui::BeginDisabled(good.empty() || !credit);
    const bool brings = ImGui::Button((speech("asset.import_now", {{"count", Number(good.size())}}) + "###import_now").c_str());
    ImGui::EndDisabled();
    Gui::BesideIfRoom(speech("asset.stop_it"));
    const bool stops = ImGui::Button((speech("asset.stop_it") + "###stop").c_str());
    if (brings) {
        std::vector<Incoming> all;
        for (const std::size_t at : good) all.push_back(importing.rows[at].incoming);
        const std::string first = all.front().id;
        if (!Done(assets_.Import(importing.kind, std::move(all), *credit))) return;
        if (importing.maker.who == Maker::Who::Mine) author_ = importing.maker.mine;
        problems_ = assets_.Check();
        if (good.size() == importing.rows.size()) {
            GoTo(first);
            return;
        }
        // The others are still to be put right.
        for (const std::size_t at : good | std::views::reverse) importing.rows.erase(importing.rows.begin() + static_cast<std::ptrdiff_t>(at));
        importing.shown = 0;
        ShowRow();
    } else if (stops) {
        importing_.reset();
        Changed();
    }
}

// ---- the view

void AssetsWindow::DrawView(const Gui::Speech& speech, Tools& tools) {
    const ImVec2 low = ImGui::GetCursorScreenPos();
    const ImVec2 space = ImGui::GetContentRegionAvail();
    // Above the question, as high as that was in the last frame.
    preview_.MoveTo(timeline_.Seconds());
    preview_.Draw(speech, tools, {space.x, std::max(space.y - (replacing_ ? replacingHeight_ + kAboveFoot : 0), 0.0F)});
    if (replacing_) DrawReplacing(speech, low, {low.x + space.x, low.y + space.y});
}

void AssetsWindow::DrawReplacing(const Gui::Speech& speech, const ImVec2 low, const ImVec2 high) {
    Replacing& replacing = *replacing_;
    const float width = std::min(kReplacingWidth, high.x - low.x);
    ImGui::SetNextWindowPos({(low.x + high.x) / 2, high.y - kAboveFoot}, ImGuiCond_Always, {0.5F, 1});
    ImGui::SetNextWindowSizeConstraints({width, 0}, {width, high.y - low.y});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8);
    ImGui::Begin("replacing", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar(2);
    Gui::Title(speech("asset.replace_title", {{"name", StemOf(replacing.asset.path)}}), ImGui::GetContentRegionAvail().x);
    Gui::ColoredWrapped(color::kMuted, replacing.file);
    const Problems& problems = replacing.incoming.checked.problems;
    DrawSaid(speech, problems);
    for (const Asset& one : replacing.same) {
        Gui::ColoredWrapped(color::kInk, speech("asset.same", {{"name", StemOf(one.path)}, {"kind", speech(one.kind->label)}, {"set", one.owner}}));
    }
    if (!replacing.same.empty() && ImGui::Checkbox((speech("asset.also_same") + "###also").c_str(), &replacing.alsoSame)) ShowReplaced();
    DrawMaker(speech, replacing.maker, assets_.CreditOf(replacing.asset.id).has_value());
    DrawNotDone(speech);
    const auto credit = replacing.maker.Written();
    ImGui::BeginDisabled(IsWrong(problems) || (!credit && replacing.maker.who != Maker::Who::AsBefore));
    const bool replaces = ImGui::Button((speech("asset.replace_now") + "###replace_now").c_str());
    ImGui::EndDisabled();
    const std::string another = speech("asset.another_file");
    Gui::BesideIfRoom(speech("asset.check_again"));
    const bool checks = ImGui::Button((speech("asset.check_again") + "###check").c_str());
    Gui::BesideIfRoom(another);
    if (ImGui::Button((another + "###another").c_str())) wish_ = Wish{Wish::To::Replace, replacing.asset.id, replacing.asset.isPicture ? "png" : "wav", {}};
    Gui::BesideIfRoom(speech("asset.stop_it"));
    const bool stops = ImGui::Button((speech("asset.stop_it") + "###stop").c_str());
    replacingHeight_ = ImGui::GetWindowHeight();
    ImGui::End();
    if (replaces) {
        const std::vector<Asset> also = replacing.alsoSame ? replacing.same : std::vector<Asset>();
        if (!Done(assets_.Replace(replacing.asset, replacing.incoming, also, credit))) return;
        if (replacing.maker.who == Maker::Who::Mine) author_ = replacing.maker.mine;
    }
    if (replaces || stops) Changed();
    else if (checks) Give({Wish::To::Replace, replacing.asset.id, {}, {}}, replacing.file);
}

void AssetsWindow::DrawMaker(const Gui::Speech& speech, Maker& maker, const bool canStay) const {
    using Who = Maker::Who;
    const auto nameOf = [&](const Who who) { return speech(who == Who::AsBefore ? "asset.maker_stays" : who == Who::Mine ? "asset.maker_mine" : "asset.maker_other"); };
    Gui::Colored(color::kMuted, speech("asset.maker"));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("###who", nameOf(maker.who).c_str())) {
        for (const Who who : {Who::AsBefore, Who::Mine, Who::Another}) {
            if (who == Who::AsBefore && !canStay) continue;
            if (ImGui::Selectable((nameOf(who) + "###who" + Number(static_cast<std::size_t>(who))).c_str(), who == maker.who)) maker.who = who;
        }
        ImGui::EndCombo();
    }
    const auto line = [&](const char* word, std::string& text) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint((std::string("###") + word).c_str(), speech(word).c_str(), &text);
    };
    if (maker.who == Who::Mine) line("asset.maker_name", maker.mine);
    if (maker.who != Who::Another) return;
    line("asset.maker_author", maker.another.madeBy);
    line("asset.maker_license", maker.another.license);
    line("asset.maker_from", maker.another.from);
}

// ---- the properties

void AssetsWindow::DrawProperties(const Gui::Speech& speech, Pictures& pictures) {
    if (importing_) return DrawRow(speech);
    const auto shown = assets_.Find(shown_);
    if (shown) DrawAsset(speech, *shown, pictures);
    else DrawNotDone(speech);
}

void AssetsWindow::DrawNotDone(const Gui::Speech& speech) const {
    if (notDone_.empty()) return;
    Gui::ColoredWrapped(color::kError, speech("asset.not_done"));
    Gui::ColoredWrapped(color::kMuted, notDone_);
}

void AssetsWindow::DrawRow(const Gui::Speech& speech) {
    Importing& importing = *importing_;
    Row& row = importing.rows[importing.shown];
    Gui::Title(FileNameOf(row.file), ImGui::GetContentRegionAvail().x);
    DrawSaid(speech, WrongWith(importing, importing.shown));
    if (ImGui::Button((speech("asset.check_again") + "###check").c_str())) {
        LookAgainAt(row);
        ShowRow();
    }
    ImGui::Separator();
    Gui::Colored(color::kMuted, speech("asset.kind"));
    const auto kind = std::ranges::find(project_->description.assets, importing.kind, &AssetKind::name);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("###kind", speech(kind->label).c_str())) {
        for (const AssetKind& one : project_->description.assets) {
            if (!TakesNew(one) || !ImGui::Selectable((speech(one.label) + "###" + one.name).c_str(), one.name == importing.kind)) continue;
            importing.kind = one.name;
            for (Row& each : importing.rows) LookAgainAt(each);
        }
        ImGui::EndCombo();
    }
    if (!kind->help.Empty()) Gui::ColoredWrapped(color::kWarning, speech(kind->help));
    Gui::Colored(color::kMuted, speech("asset.name"));
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("###name", &row.name);
    if (ImGui::IsItemDeactivatedAfterEdit()) LookAgainAt(row);
    if (!row.incoming.path.empty()) {
        Gui::Colored(color::kMuted, speech("asset.place"));
        Gui::ColoredWrapped(color::kInk, row.incoming.path);
    }
    ImGui::Separator();
    DrawMaker(speech, importing.maker, false);
}

void AssetsWindow::DrawAsset(const Gui::Speech& speech, const Asset& asset, Pictures& pictures) {
    const bool isLocked = replacing_.has_value();
    Gui::Title(StemOf(asset.path), ImGui::GetContentRegionAvail().x);
    Gui::ColoredWrapped(color::kMuted, (asset.isPicture ? speech("asset.picture_of", {{"kind", speech(asset.kind->label)}}) : speech(asset.kind->label)) +
                                           (asset.owner.empty() ? "" : "  " + asset.owner));
    if (!asset.isPicture && !asset.kind->help.Empty()) Gui::ColoredWrapped(color::kWarning, speech(asset.kind->help));
    if (!isLocked) DrawNotDone(speech);
    Problems own;
    std::ranges::copy_if(problems_, std::back_inserter(own), [&](const Problem& one) { return one.path == asset.path; });
    DrawSaid(speech, own);
    ImGui::Separator();
    const Subject& subject = preview_.Now();
    if (subject.model) {
        const auto size = subject.model->bounds.maximum - subject.model->bounds.minimum;
        Gui::ColoredWrapped(color::kInk, speech("asset.size", {{"high", Gui::Metres(size.y)}, {"wide", Gui::Metres(size.x)}, {"deep", Gui::Metres(size.z)}}));
        Gui::ColoredWrapped(color::kInk, speech("asset.inside", {{"faces", Number(subject.model->triangles)}, {"bones", Number(subject.model->bones)}}));
        ImGui::Separator();
        DrawPictures(speech, pictures);
    } else if (subject.picture) {
        Gui::ColoredWrapped(color::kInk, Number(subject.picture->Width()) + " × " + Number(subject.picture->Height()));
    }
    if (subject.clips) DrawClip(speech);
    if (subject.model || subject.picture || subject.clips) ImGui::Separator();
    DrawUses(speech, asset);
    ImGui::Separator();
    Gui::Colored(color::kMuted, speech("asset.place"));
    Gui::ColoredWrapped(color::kInk, asset.path);
    Gui::Colored(color::kMuted, speech("asset.maker"));
    const auto credit = assets_.CreditOf(asset.id);
    Gui::ColoredWrapped(credit ? color::kInk : color::kMuted, credit ? credit->madeBy + (credit->license.empty() ? "" : "  " + credit->license + "\n" + credit->from) : speech("asset.no_credit"));
    ImGui::Separator();
    ImGui::BeginDisabled(isLocked);
    const bool isExchanged = asset.isPicture || asset.kind->holds == AssetHolds::Sound;
    const std::string extension = asset.path.substr(asset.path.find_last_of('.') + 1);
    if (isExchanged && ImGui::Button((speech("asset.replace") + "###replace").c_str())) wish_ = Wish{Wish::To::Replace, asset.id, extension, {}};
    const std::string exports = speech("asset.export");
    if (isExchanged) Gui::BesideIfRoom(exports);
    if (ImGui::Button((exports + "###export").c_str())) wish_ = Wish{Wish::To::Export, asset.id, extension, FileNameOf(asset.path)};
    if (!asset.isPicture && TakesNew(*asset.kind)) DrawRemove(speech, asset);
    ImGui::EndDisabled();
}

void AssetsWindow::DrawPictures(const Gui::Speech& speech, Pictures& pictures) {
    const Subject& subject = preview_.Now();
    std::vector<std::pair<std::string, Gui::ImageRef>> all; // each once
    for (std::size_t at = 0; at < subject.images.size(); ++at) {
        const std::string& path = subject.model->pictures[at];
        if (!path.empty() && std::ranges::find(all, path, &std::pair<std::string, Gui::ImageRef>::first) == all.end()) all.emplace_back(path, subject.images[at]);
    }
    Gui::Colored(color::kMuted, speech("asset.pictures_count", {{"count", Number(all.size())}}));
    std::string wanted;
    const std::string replace = speech("asset.replace");
    for (const auto& [path, image] : all) {
        ImGui::PushID(path.c_str());
        const auto asset = std::ranges::find(assets_.All(), path, &Asset::path);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        if (image) ImGui::Image(pictures.Of(image, kThumbnailPixels), {kThumbnail, kThumbnail});
        else ImGui::Dummy({kThumbnail, kThumbnail});
        ImGui::GetWindowDrawList()->AddRect(at, {at.x + kThumbnail, at.y + kThumbnail}, color::kLine);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        if (asset == assets_.All().end()) {
            Gui::ColoredWrapped(color::kError, speech("asset.picture_missing", {{"file", path}}));
        } else {
            const float room = ImGui::GetContentRegionAvail().x - Gui::ButtonWidth(replace) - ImGui::GetStyle().ItemSpacing.x;
            const bool isReplaced = replacing_ && replacing_->asset.id == asset->id;
            if (ImGui::Selectable((Gui::Shortened(StemOf(path), room) + "###picture").c_str(), isReplaced, ImGuiSelectableFlags_None, {std::max(room, 1.0F), 0})) wanted = asset->id;
            ImGui::SameLine();
            ImGui::BeginDisabled(replacing_.has_value());
            if (ImGui::Button((replace + "###replace").c_str())) wish_ = Wish{Wish::To::Replace, asset->id, "png", {}};
            ImGui::EndDisabled();
        }
        ImGui::PopID();
    }
    if (!wanted.empty()) GoTo(wanted);
}

void AssetsWindow::DrawUses(const Gui::Speech& speech, const Asset& asset) {
    const std::size_t count = uses_.size() + models_.size();
    Gui::Colored(color::kMuted, count == 0 ? speech("asset.no_uses") : speech("asset.uses", {{"count", Number(count)}}));
    std::string wanted;
    for (const Asset& one : models_) {
        if (ImGui::Selectable((Gui::Shortened(StemOf(one.path) + "  " + speech(one.kind->label), ImGui::GetContentRegionAvail().x) + "###" + one.id).c_str())) wanted = one.id;
    }
    for (std::size_t at = 0; at < uses_.size(); ++at) {
        const std::string name = elsewhere_.nameOf(speech, uses_[at]);
        ImGui::PushID(static_cast<int>(at));
        // There is nowhere to go to for one that nobody has a name for.
        if (name.empty()) Gui::ColoredWrapped(color::kMuted, uses_[at].path + (uses_[at].member.empty() ? "" : "  " + uses_[at].member));
        else if (Gui::WrappedChoice(name)) use_ = uses_[at];
        ImGui::PopID();
    }
    if (!wanted.empty() && wanted != asset.id) GoTo(wanted);
}

void AssetsWindow::DrawRemove(const Gui::Speech& speech, const Asset& asset) {
    const std::string text = speech("asset.remove");
    Gui::BesideIfRoom(text);
    ImGui::BeginDisabled(!uses_.empty());
    const bool isAsked = ImGui::IsKeyPressed(ImGuiKey_Delete, false) && !ImGui::GetIO().WantTextInput && uses_.empty() && !replacing_;
    if (ImGui::Button((text + "###remove").c_str()) || isAsked) ImGui::OpenPopup("remove");
    ImGui::EndDisabled();
    if (!uses_.empty()) Gui::ColoredWrapped(color::kMuted, speech("asset.remove_used"));
    if (!ImGui::BeginPopup("remove")) return;
    ImGui::TextUnformatted(speech("asset.remove_asks", {{"name", StemOf(asset.path)}}).c_str());
    Gui::Colored(color::kMuted, speech("asset.remove_undo", {{"key", std::string(Gui::kCommandKey)}}));
    if (ImGui::Button((speech("asset.remove_now") + "###remove_now").c_str())) {
        ImGui::CloseCurrentPopup();
        if (Done(assets_.Remove(asset, elsewhere_.open()))) Changed();
    }
    ImGui::EndPopup();
}

// ---- a clip

void AssetsWindow::DrawClip(const Gui::Speech& speech) {
    const Model::ModelData& clips = *preview_.Now().clips;
    if (clips.clips.size() > 1) {
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("###clip", Clip().name.c_str())) {
            for (std::uint32_t at = 0; at < clips.clips.size(); ++at) {
                if (!ImGui::Selectable((clips.clips[at].name + "###clip" + Number(at)).c_str(), at == clip_)) continue;
                clip_ = at;
                wanted_ = shown_;
            }
            ImGui::EndCombo();
        }
    }
    Gui::ColoredWrapped(color::kInk, speech("asset.clip_long", {{"now", SecondsText(Clip().duration)}}));
    if (preview_.Now().moved.empty()) Gui::ColoredWrapped(color::kWarning, speech("asset.fits_none"));
    const auto sounding = std::ranges::count_if(timeline_.Strips(), [](const Strip& strip) { return strip.moment.sound.has_value(); });
    if (sounding == 0) return;
    Gui::Colored(color::kMuted, speech("asset.clip_sounds", {{"count", std::to_string(sounding)}}));
    for (const Strip& strip : timeline_.Strips()) {
        if (!strip.moment.sound) continue;
        const bool isOfClip = !strip.moment.place.empty();
        std::string line = strip.name;
        if (isOfClip) line += "  " + speech("asset.seconds", {{"now", SecondsText(strip.moment.seconds)}});
        if (!isOfClip || strip.moment.known != nullptr) line += "  " + NameOf(speech, strip.moment);
        Gui::ColoredWrapped(color::kInk, line);
    }
}

void AssetsWindow::Update(audio_preview::PreviewPlayer& preview, const bool isShown) {
    // Not in the middle of drawing what is replaced by it.
    if (!wanted_.empty()) Look(std::exchange(wanted_, {}));
    if (!isShown || !preview_.Now().clips) timeline_.Stop();
    timeline_.Update(preview, GYO::Engine::Time::Now());
}

void AssetsWindow::DrawTimeline(const Gui::Speech& speech) {
    timeline_.DrawControls(speech);
    const std::string now = speech("asset.seconds", {{"now", SecondsText(timeline_.Seconds())}});
    for (std::size_t at = 0; at < on_.size(); ++at) {
        const On& on = on_[at];
        if (on.models.size() < 2) continue;
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        Gui::Colored(color::kMuted, speech("asset.seen_on"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(kModels);
        const auto nameOf = [&](const std::string& id) {
            const auto one = assets_.Find(id);
            return one ? StemOf(one->path) : id;
        };
        const Asset asset = *assets_.Find(shown_);
        if (!ImGui::BeginCombo(("###on" + Number(at)).c_str(), nameOf(on.shown).c_str())) continue;
        for (const std::string& id : on.models) {
            if (!ImGui::Selectable((nameOf(id) + "###" + id).c_str(), id == on.shown)) continue;
            onto_[asset.kind->moves[at] + "/" + asset.owner] = id;
            wanted_ = shown_;
        }
        ImGui::EndCombo();
    }
    // Nothing but the moments' own file names it.
    const auto asset = assets_.Find(shown_);
    const std::string markers = asset && asset->kind->markers ? PlaceOf(asset->kind->markers->place, asset->owner, {}, {}).path : std::string();
    if (std::ranges::all_of(uses_, [&](const Use& use) { return use.path == markers; })) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        Gui::Colored(color::kWarning, speech("asset.clip_unused"));
    }
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(now.c_str()).x, 0.0F));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(now.c_str());
    timeline_.DrawRows(speech);
}

// ---- below

const Problem* AssetsWindow::DrawProblems(const Gui::Speech& speech) const {
    const Problem* clicked = nullptr;
    for (std::size_t at = 0; at < problems_.size(); ++at) {
        const Problem& one = problems_[at];
        ImGui::PushStyleColor(ImGuiCol_Text, Gui::ColorOf(one.severity));
        if (ImGui::Selectable((one.path + "  " + one.Message(speech.words, speech.language) + "###asset" + Number(at)).c_str())) clicked = &one;
        ImGui::PopStyleColor();
    }
    return clicked;
}

std::vector<Gui::Hint> AssetsWindow::Hints(const Gui::Speech& speech) const {
    if (importing_) return {{"", speech("asset.source_stays")}};
    if (replacing_) return {{"", speech("asset.uses_stay")}};
    std::vector<Gui::Hint> hints = preview_.Hints(speech);
    if (preview_.Now().clips) {
        hints.push_back({"Space", speech("hint.asset_plays")});
        hints.push_back({", .", speech("hint.asset_frame")});
    }
    hints.push_back({std::string(Gui::kCommandKey) + " Z", speech("window.undo")});
    return hints;
}

} // namespace editor::assets::gui
