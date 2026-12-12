#include "Docking.h"
#include "Files/PlatformFile.h"
#include <nlohmann/json.hpp>
#include <set>

namespace LSG::Slate {
namespace {
using FJson = nlohmann::json;
constexpr std::size_t MaxTabs = 128, MaxLayoutBytes = 65536, MaxDepth = 16;
bool ValidId(const std::string& Id) {
    return !Id.empty() && Id.size() <= 64 && std::all_of(Id.begin(), Id.end(), [](unsigned char C) {
        return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_' || C == '.' || C == '-';
    });
}
bool ValidBounds(FRect B) {
    return std::isfinite(B.X) && std::isfinite(B.Y) && std::isfinite(B.W) && std::isfinite(B.H) &&
        std::abs(B.X) <= 16384 && std::abs(B.Y) <= 16384 && B.W >= 120 && B.H >= 80 && B.W <= 8192 && B.H <= 8192;
}
FDockNode* Find(FDockNode& Node, unsigned Id) {
    if (Node.Id == Id) return &Node;
    for (auto& Child : Node.Children) if (auto* Result = Find(Child, Id)) return Result;
    return nullptr;
}
FDockNode* FindTab(FDockNode& Node, const std::string& Id) {
    if (std::find(Node.Tabs.begin(), Node.Tabs.end(), Id) != Node.Tabs.end()) return &Node;
    for (auto& Child : Node.Children) if (auto* Result = FindTab(Child, Id)) return Result;
    return nullptr;
}
unsigned MaxNode(const FDockNode& Node) {
    unsigned Result = Node.Id;
    for (const auto& Child : Node.Children) Result = std::max(Result, MaxNode(Child));
    return Result;
}
void Remove(FEditorLayout& Layout, const std::string& Id) {
    if (auto* Node = FindTab(Layout.Root, Id)) {
        std::erase(Node->Tabs, Id);
        if (Node->Active == Id) Node->Active = Node->Tabs.empty() ? "" : Node->Tabs.front();
    }
    std::erase(Layout.FloatingOrder, Id);
}
bool Empty(const FDockNode& Node) { return Node.Tabs.empty() && Node.Children.empty(); }
void Normalize(FDockNode& Node) {
    for (auto& Child : Node.Children) Normalize(Child);
    std::erase_if(Node.Children, [](const auto& Child) { return Empty(Child); });
    if (Node.Children.size() == 1) { auto Child = std::move(Node.Children.front()); Node = std::move(Child); }
}
std::string DefaultKey(const std::string& Mode, ELayoutPreset Preset) { return Mode + (Preset == ELayoutPreset::Phone ? "/Phone" : "/Tablet"); }
FJson EncodeNode(const FDockNode& Node) {
    FJson Children = FJson::array();
    for (const auto& Child : Node.Children) Children.push_back(EncodeNode(Child));
    return {{"id", Node.Id}, {"vertical", Node.bVertical}, {"ratio", Node.Ratio}, {"tabs", Node.Tabs}, {"active", Node.Active}, {"children", Children}};
}
bool DecodeNode(const FJson& J, FDockNode& Node, unsigned Depth, unsigned& Count) {
    if (Depth > MaxDepth || ++Count > MaxTabs * 2 || !J.is_object() ||
        !J.contains("id") || !J["id"].is_number_unsigned() || J["id"].get<std::uint64_t>() > 1000000 ||
        !J.contains("vertical") || !J["vertical"].is_boolean() || !J.contains("ratio") || !J["ratio"].is_number() ||
        !J.contains("active") || !J["active"].is_string() || !J.contains("tabs") || !J["tabs"].is_array() ||
        J["tabs"].size() > MaxTabs || !J.contains("children") || !J["children"].is_array() || J["children"].size() > 2) return false;
    Node.Id = J["id"].get<unsigned>(); Node.bVertical = J["vertical"].get<bool>(); Node.Ratio = J["ratio"].get<float>(); Node.Active = J["active"].get<std::string>();
    for (const auto& Tab : J["tabs"]) { if (!Tab.is_string()) return false; Node.Tabs.push_back(Tab.get<std::string>()); }
    for (const auto& Child : J["children"]) { FDockNode Value; if (!DecodeNode(Child, Value, Depth + 1, Count)) return false; Node.Children.push_back(std::move(Value)); }
    return true;
}
}
bool FTabManager::RegisterTab(FTabDefinition Definition) {
    CheckThread();
    if (!ValidId(Definition.Id) || !ValidId(Definition.Mode) || Definition.Title.empty() || Definition.Title.size() > 128 || !Definition.Spawn || Definitions.size() >= MaxTabs || Definitions.contains(Definition.Id)) return false;
    Layout.Tabs.emplace(Definition.Id, FTabLocation{});
    Definitions.emplace(Definition.Id, std::move(Definition)); ++Revision; return true;
}
bool FTabManager::Validate(const FEditorLayout& Value) const {
    if (!ValidId(Value.Mode) || Value.Tabs.size() != Definitions.size() || Value.FloatingOrder.size() > Definitions.size()) return false;
    std::set<std::string> Docked, Floating;
    std::set<unsigned> Nodes;
    const auto Visit = [&](const auto& Self, const FDockNode& Node, unsigned Depth, bool bRoot) -> bool {
        if (Depth > MaxDepth || Node.Id == 0 || Node.Id > 1000000 || !Nodes.insert(Node.Id).second || !std::isfinite(Node.Ratio) || Node.Ratio < .1f || Node.Ratio > .9f) return false;
        if (!Node.Children.empty()) {
            if (Node.Children.size() != 2 || !Node.Tabs.empty() || !Node.Active.empty()) return false;
            for (const auto& Child : Node.Children) if (!Self(Self, Child, Depth + 1, false)) return false;
        } else {
            if (Node.Tabs.empty()) return bRoot && Node.Active.empty();
            if (std::find(Node.Tabs.begin(), Node.Tabs.end(), Node.Active) == Node.Tabs.end()) return false;
            for (const auto& Tab : Node.Tabs) if (!Definitions.contains(Tab) || !Docked.insert(Tab).second) return false;
        }
        return true;
    };
    if (!Visit(Visit, Value.Root, 0, true)) return false;
    for (const auto& Id : Value.FloatingOrder) if (!Definitions.contains(Id) || !Floating.insert(Id).second) return false;
    for (const auto& [Id, Tab] : Value.Tabs) {
        if (!Definitions.contains(Id) || !ValidBounds(Tab.Bounds) || static_cast<int>(Tab.Placement) < 0 || static_cast<int>(Tab.Placement) > 5) return false;
        if ((Tab.Placement == ETabPlacement::Docked) != Docked.contains(Id) || (Tab.Placement == ETabPlacement::Floating) != Floating.contains(Id)) return false;
    }
    return true;
}
bool FTabManager::Publish(FEditorLayout Value) {
    CheckThread();
    if (!Validate(Value)) return false;
    Layout = std::move(Value); ++Revision; return true;
}
void FTabManager::SetDefaultLayout(std::string Mode, ELayoutPreset Preset, FEditorLayout Value) {
    CheckThread();
    Value.Mode = Mode; Value.Preset = Preset;
    if (Validate(Value)) Defaults[DefaultKey(Mode, Preset)] = std::move(Value);
}
bool FTabManager::ResetLayout(const std::string& Mode, ELayoutPreset Preset) {
    const auto It = Defaults.find(DefaultKey(Mode, Preset)); return It != Defaults.end() && Publish(It->second);
}
bool FTabManager::OpenTab(const std::string& Id) {
    if (!Definitions.contains(Id)) return false;
    if (!Definitions.at(Id).bNomad && Definitions.at(Id).Mode != Layout.Mode) return false;
    if (Layout.Tabs.at(Id).Placement != ETabPlacement::Closed) return ActivateTab(Id);
    auto New = Layout;
    auto* Node = &New.Root; while (!Node->Children.empty()) Node = &Node->Children.front();
    Node->Tabs.push_back(Id); Node->Active = Id; New.Tabs.at(Id).Placement = ETabPlacement::Docked;
    return Publish(std::move(New));
}
bool FTabManager::CloseTab(const std::string& Id) {
    if (!Definitions.contains(Id)) return false;
    auto New = Layout; Remove(New, Id); Normalize(New.Root); New.Tabs.at(Id).Placement = ETabPlacement::Closed; return Publish(std::move(New));
}
bool FTabManager::ActivateTab(const std::string& Id) {
    if (!Definitions.contains(Id)) return false;
    auto New = Layout;
    if (auto* Node = FindTab(New.Root, Id)) Node->Active = Id;
    else if (New.Tabs.at(Id).Placement == ETabPlacement::Floating) { std::erase(New.FloatingOrder, Id); New.FloatingOrder.push_back(Id); }
    else return New.Tabs.at(Id).Placement != ETabPlacement::Closed;
    return Publish(std::move(New));
}
bool FTabManager::DockTab(const std::string& Id, unsigned Target, EDockEdge Edge) {
    if (!Definitions.contains(Id) || static_cast<int>(Edge) < 0 || static_cast<int>(Edge) > 4) return false;
    auto New = Layout; auto* Node = Find(New.Root, Target);
    if (!Node || !Node->Children.empty()) return false;
    Remove(New, Id);
    if (Edge == EDockEdge::Center || Node->Tabs.empty()) { Node->Tabs.push_back(Id); Node->Active = Id; }
    else {
        const unsigned NextId = MaxNode(New.Root) + 1;
        auto Old = *Node; Old.Id = NextId;
        FDockNode Added; Added.Id = NextId + 1; Added.Tabs = {Id}; Added.Active = Id;
        Node->Tabs.clear(); Node->Active.clear(); Node->bVertical = Edge == EDockEdge::Top || Edge == EDockEdge::Bottom; Node->Ratio = .5f;
        Node->Children = (Edge == EDockEdge::Left || Edge == EDockEdge::Top) ? std::vector<FDockNode>{Added, Old} : std::vector<FDockNode>{Old, Added};
    }
    New.Tabs.at(Id).Placement = ETabPlacement::Docked; Normalize(New.Root); return Publish(std::move(New));
}
bool FTabManager::FloatTab(const std::string& Id, FRect Bounds) {
    if (!Definitions.contains(Id) || !ValidBounds(Bounds)) return false;
    auto New = Layout; Remove(New, Id); Normalize(New.Root); New.Tabs.at(Id) = {ETabPlacement::Floating, Bounds}; New.FloatingOrder.push_back(Id); return Publish(std::move(New));
}
bool FTabManager::SetPlacement(const std::string& Id, ETabPlacement Placement) {
    if (!Definitions.contains(Id) || Placement < ETabPlacement::LeftSide || Placement > ETabPlacement::Drawer) return false;
    auto New = Layout; Remove(New, Id); Normalize(New.Root); New.Tabs.at(Id).Placement = Placement; return Publish(std::move(New));
}
bool FTabManager::SetFloatingBounds(const std::string& Id, FRect Bounds) {
    if (!Definitions.contains(Id) || Layout.Tabs.at(Id).Placement != ETabPlacement::Floating || !ValidBounds(Bounds)) return false;
    auto New = Layout; New.Tabs.at(Id).Bounds = Bounds; return Publish(std::move(New));
}
bool FTabManager::SetSplitRatio(unsigned Id, float Ratio) {
    if (!std::isfinite(Ratio)) return false;
    auto New = Layout; auto* Node = Find(New.Root, Id);
    if (!Node || Node->Children.empty()) return false;
    Node->Ratio = std::clamp(Ratio, .1f, .9f); return Publish(std::move(New));
}
std::string FTabManager::SaveJson() const {
    CheckThread();
    if (!Validate(Layout)) return {};
    FJson Tabs = FJson::object();
    for (const auto& [Id, Tab] : Layout.Tabs) Tabs[Id] = {{"placement", static_cast<int>(Tab.Placement)}, {"bounds", {Tab.Bounds.X, Tab.Bounds.Y, Tab.Bounds.W, Tab.Bounds.H}}};
    auto Text = FJson{{"version", 1}, {"mode", Layout.Mode}, {"preset", Layout.Preset == ELayoutPreset::Phone ? "Phone" : "Tablet"},
        {"root", EncodeNode(Layout.Root)}, {"tabs", Tabs}, {"floatingOrder", Layout.FloatingOrder}}.dump(2);
    return Text.size() <= MaxLayoutBytes ? Text : std::string{};
}
bool FTabManager::RestoreJson(const std::string& Text) {
    if (Text.size() > MaxLayoutBytes) return false;
    unsigned ParseDepth = 0;
    bool bTooDeep = false;
    const auto Callback = [&](int Depth, FJson::parse_event_t, FJson&) { if (Depth > 64) bTooDeep = true; return !bTooDeep; };
    const auto J = FJson::parse(Text, Callback, false);
    if (bTooDeep || !J.is_object() || !J.contains("version") || !J["version"].is_number_integer() || J["version"] != 1 ||
        !J.contains("mode") || !J["mode"].is_string() || !J.contains("preset") || !J["preset"].is_string() ||
        !J.contains("root") || !J.contains("tabs") || !J["tabs"].is_object() || J["tabs"].size() > MaxTabs ||
        !J.contains("floatingOrder") || !J["floatingOrder"].is_array() || J["floatingOrder"].size() > MaxTabs) return false;
    FEditorLayout New; New.Mode = J["mode"].get<std::string>();
    const auto Preset = J["preset"].get<std::string>(); if (Preset != "Phone" && Preset != "Tablet") return false;
    New.Preset = Preset == "Phone" ? ELayoutPreset::Phone : ELayoutPreset::Tablet;
    if (!DecodeNode(J["root"], New.Root, 0, ParseDepth)) return false;
    for (const auto& [Id, T] : J["tabs"].items()) {
        if (!T.is_object() || !T.contains("placement") || !T["placement"].is_number_integer() || T["placement"] < 0 || T["placement"] > 5 ||
            !T.contains("bounds") || !T["bounds"].is_array() || T["bounds"].size() != 4) return false;
        for (const auto& N : T["bounds"]) if (!N.is_number()) return false;
        New.Tabs[Id] = {static_cast<ETabPlacement>(T["placement"].get<int>()), {T["bounds"][0].get<float>(), T["bounds"][1].get<float>(), T["bounds"][2].get<float>(), T["bounds"][3].get<float>()}};
    }
    for (const auto& Tab : J["floatingOrder"]) { if (!Tab.is_string()) return false; New.FloatingOrder.push_back(Tab.get<std::string>()); }
    return Publish(std::move(New));
}
bool FTabManager::SaveFile(const std::string& Path) const {
    const auto Text = SaveJson(); return !Text.empty() && FPlatformFile::WriteStringToFile(LString(Path.c_str()), LString(Text.c_str()));
}
bool FTabManager::RestoreFile(const std::string& Path) {
    const LString File(Path.c_str()); const auto Size = FPlatformFile::FileSize(File);
    if (Size < 0 || Size > static_cast<int64>(MaxLayoutBytes)) return false;
    LString Text; return FPlatformFile::ReadFileToString(File, Text) && RestoreJson(*Text);
}
} // namespace LSG::Slate
