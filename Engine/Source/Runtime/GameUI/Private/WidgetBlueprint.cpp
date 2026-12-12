#include "WidgetBlueprint.h"

#include <limits>
#include <nlohmann/json.hpp>
#include <set>

#include "Files/PlatformFile.h"

namespace LSG::GameUI {
namespace {
using FJson = nlohmann::json;
constexpr const char* KindNames[] = {
    "Canvas", "Overlay", "Horizontal Box", "Vertical Box", "Grid",      "Scroll Box", "Button",
    "Text",   "Image",   "Progress Bar",   "Slider",       "Check Box", "Text Box",   "List View"};
bool TextValid(const std::string& S) {
    if (S.size() > 4096 || S.find('\0') != std::string::npos) return false;
    // Reject malformed UTF-8 before passing user text to JSON, fonts or JNI.
    for (std::size_t I = 0; I < S.size();) {
        const auto C = static_cast<unsigned char>(S[I++]);
        if (C < 0x80) continue;
        const int N = C >= 0xc2 && C <= 0xdf   ? 1
                      : C >= 0xe0 && C <= 0xef ? 2
                      : C >= 0xf0 && C <= 0xf4 ? 3
                                               : -1;
        if (N < 0 || I + N > S.size()) return false;
        const auto Next = static_cast<unsigned char>(S[I]);
        if ((C == 0xe0 && Next < 0xa0) || (C == 0xed && Next >= 0xa0) ||
            (C == 0xf0 && Next < 0x90) || (C == 0xf4 && Next >= 0x90))
            return false;
        for (int J = 0; J < N; ++J)
            if ((static_cast<unsigned char>(S[I++]) & 0xc0) != 0x80) return false;
    }
    return true;
}
bool Number(const FJson& J, float& Out) {
    if (!J.is_number()) return false;
    const double V = J.get<double>();
    if (!std::isfinite(V) || std::abs(V) > 65536) return false;
    Out = static_cast<float>(V);
    return true;
}
bool Id(const FJson& J, std::uint32_t& Out) {
    if (J.is_number_unsigned()) {
        if (J.get<std::uint64_t>() > 65535) return false;
        Out = J.get<std::uint32_t>();
        return true;
    }
    if (!J.is_number_integer()) return false;
    const auto Value = J.get<std::int64_t>();
    if (Value < 0 || Value > 65535) return false;
    Out = static_cast<std::uint32_t>(Value);
    return true;
}
bool String(const FJson& J, std::string& Out) {
    if (!J.is_string()) return false;
    Out = J.get<std::string>();
    return TextValid(Out);
}
bool Array(const FJson& J, float* Out, std::size_t N) {
    if (!J.is_array() || J.size() != N) return false;
    for (std::size_t I = 0; I < N; ++I)
        if (!Number(J[I], Out[I])) return false;
    return true;
}
FWidgetNode Node(std::uint32_t IdValue, std::uint32_t Parent, EWidgetKind Kind,
                 const std::string& Name, FRect Bounds) {
    FWidgetNode N;
    N.Id = IdValue;
    N.Parent = Parent;
    N.Kind = Kind;
    N.Name = Name;
    N.Text = Name;
    N.Layout.Offsets = Bounds;
    return N;
}
}  // namespace
const char* WidgetKindName(EWidgetKind K) {
    const auto I = static_cast<unsigned>(K);
    return I < 14 ? KindNames[I] : "Unknown";
}
bool IsPanel(EWidgetKind K) { return K >= EWidgetKind::Canvas && K <= EWidgetKind::ScrollBox; }
const FWidgetNode* FWidgetBlueprint::Find(std::uint32_t IdValue) const {
    for (const auto& N : Nodes)
        if (N.Id == IdValue) return &N;
    return nullptr;
}
FWidgetNode* FWidgetBlueprint::Find(std::uint32_t IdValue) {
    for (auto& N : Nodes)
        if (N.Id == IdValue) return &N;
    return nullptr;
}
bool FWidgetBlueprint::Validate(std::string& Error) const {
    const auto Fail = [&](const char* Message) {
        Error = Message;
        return false;
    };
    if (!TextValid(Name) || Name.empty() || Nodes.empty() || Nodes.size() > MaxNodes)
        return Fail("Invalid document name or widget count");
    std::set<std::uint32_t> Ids;
    std::set<std::string> Names;
    std::map<std::uint32_t, unsigned> Children;
    unsigned Roots = 0;
    std::size_t Budget = Name.size() + 1024;
    for (const auto& N : Nodes) {
        if (!N.Id || N.Id > 65535 || !Ids.insert(N.Id).second || N.Name.empty() ||
            !Names.insert(N.Name).second || static_cast<unsigned>(N.Kind) >= 14)
            return Fail("Widget IDs and names must be unique");
        if (!N.Parent) {
            ++Roots;
            if (!IsPanel(N.Kind)) return Fail("Root must be a panel");
        }
        Budget += 2048;
        for (const auto* S : {&N.Name, &N.Text, &N.TextKey, &N.TextBinding, &N.ValueBinding,
                              &N.VisibleBinding, &N.Action, &N.Image}) {
            if (!TextValid(*S)) return Fail("Invalid or oversized UTF-8 text");
            Budget += S->size() * 6;
        }
        const auto& L = N.Layout;
        for (float V : {L.AnchorMin.X, L.AnchorMin.Y, L.AnchorMax.X, L.AnchorMax.Y, L.Alignment.X,
                        L.Alignment.Y})
            if (!std::isfinite(V) || V < 0 || V > 1)
                return Fail("Anchors and alignment must be within 0..1");
        if (L.AnchorMin.X > L.AnchorMax.X || L.AnchorMin.Y > L.AnchorMax.Y || L.Row < 0 ||
            L.Row > 63 || L.Column < 0 || L.Column > 63)
            return Fail("Invalid anchor range or grid cell");
        for (float V : {L.Offsets.X, L.Offsets.Y, L.Offsets.W, L.Offsets.H})
            if (!std::isfinite(V) || std::abs(V) > 16384)
                return Fail("Offsets must be finite and within 16384");
        if (L.Offsets.W < 0 || L.Offsets.H < 0 || !std::isfinite(N.Value) || N.Value < 0 ||
            N.Value > 1 || !std::isfinite(N.FontSize) || N.FontSize < 8 || N.FontSize > 128 ||
            N.Items.size() > 5000)
            return Fail("Invalid widget size, value, font or list");
        for (const auto& S : N.Items) {
            if (!TextValid(S)) return Fail("Invalid list text");
            Budget += S.size() * 6 + 16;
        }
        if (Budget > MaxBytes) return Fail("UI document exceeds its memory budget");
        if (N.Parent) {
            const auto* P = Find(N.Parent);
            if (!P || (!IsPanel(P->Kind) && P->Kind != EWidgetKind::Button))
                return Fail("Parent must accept children");
            if (++Children[N.Parent] > 1 &&
                (P->Kind == EWidgetKind::ScrollBox || P->Kind == EWidgetKind::Button))
                return Fail("Button and Scroll Box accept one child");
        }
        std::set<std::uint32_t> Path;
        for (auto* P = &N; P; P = P->Parent ? Find(P->Parent) : nullptr)
            if (!Path.insert(P->Id).second || Path.size() > 32)
                return Fail("Widget cycle or hierarchy deeper than 32");
    }
    if (Roots != 1) return Fail("Exactly one root is required");
    if (Animations.size() > 128 || Translations.size() > 32)
        return Fail("Too many animations or languages");
    std::set<std::string> AnimationNames;
    for (const auto& A : Animations) {
        Budget += A.Name.size() * 6 + A.Keys.size() * 96 + 256;
        if (!Find(A.Target) || A.Name.empty() || !TextValid(A.Name) ||
            !AnimationNames.insert(A.Name).second || static_cast<unsigned>(A.Property) > 2 ||
            A.Keys.empty() || A.Keys.size() > 256)
            return Fail("Invalid animation target, name or keys");
        float Last = -1;
        for (const auto& K : A.Keys) {
            if (!std::isfinite(K.Time) || K.Time < 0 || K.Time > 600 || K.Time <= Last ||
                !std::isfinite(K.Value) || std::abs(K.Value) > 16384 ||
                (A.Property == EAnimatedProperty::Value && (K.Value < 0 || K.Value > 1)))
                return Fail("Animation keys must be ordered and in range");
            Last = K.Time;
        }
    }
    for (const auto& [Locale, Table] : Translations) {
        if (Locale.empty() || !TextValid(Locale) || Table.size() > 1024)
            return Fail("Invalid language table");
        Budget += Locale.size() * 6 + 32;
        for (const auto& [K, V] : Table) {
            if (K.empty() || !TextValid(K) || !TextValid(V)) return Fail("Invalid translated text");
            Budget += (K.size() + V.size()) * 6 + 32;
        }
    }
    if (Budget > MaxBytes) return Fail("UI document exceeds its memory budget");
    Error.clear();
    return true;
}
std::string FWidgetBlueprint::ToJson() const {
    std::string Error;
    if (!Validate(Error)) return {};
    FJson J = {{"version", 1},
               {"name", Name},
               {"nodes", FJson::array()},
               {"animations", FJson::array()},
               {"translations", Translations}};
    for (const auto& N : Nodes) {
        const auto& L = N.Layout;
        J["nodes"].push_back(
            {{"id", N.Id},
             {"parent", N.Parent},
             {"kind", static_cast<unsigned>(N.Kind)},
             {"name", N.Name},
             {"text", N.Text},
             {"textKey", N.TextKey},
             {"textBinding", N.TextBinding},
             {"valueBinding", N.ValueBinding},
             {"visibleBinding", N.VisibleBinding},
             {"action", N.Action},
             {"image", N.Image},
             {"items", N.Items},
             {"value", N.Value},
             {"fontSize", N.FontSize},
             {"visible", N.bVisible},
             {"enabled", N.bEnabled},
             {"anchors", {L.AnchorMin.X, L.AnchorMin.Y, L.AnchorMax.X, L.AnchorMax.Y}},
             {"alignment", {L.Alignment.X, L.Alignment.Y}},
             {"offsets", {L.Offsets.X, L.Offsets.Y, L.Offsets.W, L.Offsets.H}},
             {"row", L.Row},
             {"column", L.Column}});
    }
    for (const auto& A : Animations) {
        FJson Keys = FJson::array();
        for (const auto& K : A.Keys) Keys.push_back({K.Time, K.Value});
        J["animations"].push_back({{"name", A.Name},
                                   {"target", A.Target},
                                   {"property", static_cast<unsigned>(A.Property)},
                                   {"loop", A.bLoop},
                                   {"keys", Keys}});
    }
    auto Result = J.dump(2);
    return Result.size() <= MaxBytes ? Result : std::string{};
}
bool FWidgetBlueprint::FromJson(const std::string& Text, FWidgetBlueprint& Out,
                                std::string& Error) {
    const auto Fail = [&] {
        Error = "Invalid or unsupported widget document";
        return false;
    };
    if (Text.size() > MaxBytes) return Fail();
    // Bound nesting before the JSON parser sees a potentially hostile document.
    unsigned Depth = 0;
    bool bInString = false, bEscape = false;
    for (const char C : Text) {
        if (bInString) {
            if (bEscape)
                bEscape = false;
            else if (C == '\\')
                bEscape = true;
            else if (C == '"')
                bInString = false;
        } else if (C == '"')
            bInString = true;
        else if (C == '[' || C == '{') {
            if (++Depth > 48) return Fail();
        } else if (C == ']' || C == '}') {
            if (!Depth) return Fail();
            --Depth;
        }
    }
    const auto J = FJson::parse(Text, nullptr, false);
    if (!J.is_object() || !J.contains("version") || !J["version"].is_number_integer() ||
        J["version"] != 1 || !J.contains("name") || !J.contains("nodes") ||
        !J["nodes"].is_array() || J["nodes"].size() > MaxNodes || !J.contains("animations") ||
        !J["animations"].is_array() || J["animations"].size() > 128 ||
        !J.contains("translations") || !J["translations"].is_object() ||
        J["translations"].size() > 32)
        return Fail();
    FWidgetBlueprint New;
    if (!String(J["name"], New.Name)) return Fail();
    for (const auto& V : J["nodes"]) {
        if (!V.is_object()) return Fail();
        for (const auto* K :
             {"id",          "parent",       "kind",           "name",    "text",    "textKey",
              "textBinding", "valueBinding", "visibleBinding", "action",  "image",   "items",
              "value",       "fontSize",     "visible",        "enabled", "anchors", "alignment",
              "offsets",     "row",          "column"})
            if (!V.contains(K)) return Fail();
        FWidgetNode N;
        std::uint32_t K = 0, Row = 0, Column = 0;
        if (!Id(V["id"], N.Id) || !Id(V["parent"], N.Parent) || !Id(V["kind"], K) || K >= 14 ||
            !Id(V["row"], Row) || !Id(V["column"], Column) || Row > 63 || Column > 63)
            return Fail();
        N.Kind = static_cast<EWidgetKind>(K);
        N.Layout.Row = static_cast<int>(Row);
        N.Layout.Column = static_cast<int>(Column);
        for (auto Pair : {std::pair{"name", &N.Name},
                          {"text", &N.Text},
                          {"textKey", &N.TextKey},
                          {"textBinding", &N.TextBinding},
                          {"valueBinding", &N.ValueBinding},
                          {"visibleBinding", &N.VisibleBinding},
                          {"action", &N.Action},
                          {"image", &N.Image}})
            if (!String(V[Pair.first], *Pair.second)) return Fail();
        float Anchors[4], Alignment[2], Offsets[4];
        if (!Array(V["anchors"], Anchors, 4) || !Array(V["alignment"], Alignment, 2) ||
            !Array(V["offsets"], Offsets, 4) || !Number(V["value"], N.Value) ||
            !Number(V["fontSize"], N.FontSize) || !V["visible"].is_boolean() ||
            !V["enabled"].is_boolean() || !V["items"].is_array() || V["items"].size() > 5000)
            return Fail();
        N.Layout.AnchorMin = {Anchors[0], Anchors[1]};
        N.Layout.AnchorMax = {Anchors[2], Anchors[3]};
        N.Layout.Alignment = {Alignment[0], Alignment[1]};
        N.Layout.Offsets = {Offsets[0], Offsets[1], Offsets[2], Offsets[3]};
        N.bVisible = V["visible"].get<bool>();
        N.bEnabled = V["enabled"].get<bool>();
        for (const auto& Item : V["items"]) {
            std::string S;
            if (!String(Item, S)) return Fail();
            N.Items.push_back(std::move(S));
        }
        New.Nodes.push_back(std::move(N));
    }
    for (const auto& V : J["animations"]) {
        if (!V.is_object()) return Fail();
        for (const auto* K : {"name", "target", "property", "loop", "keys"})
            if (!V.contains(K)) return Fail();
        FWidgetAnimation A;
        std::uint32_t P = 0;
        if (!String(V["name"], A.Name) || !Id(V["target"], A.Target) || !Id(V["property"], P) ||
            P > 2 || !V["loop"].is_boolean() || !V["keys"].is_array() || V["keys"].size() > 256)
            return Fail();
        A.Property = static_cast<EAnimatedProperty>(P);
        A.bLoop = V["loop"].get<bool>();
        for (const auto& K : V["keys"]) {
            float Pair[2];
            if (!Array(K, Pair, 2)) return Fail();
            A.Keys.push_back({Pair[0], Pair[1]});
        }
        New.Animations.push_back(std::move(A));
    }
    for (auto It = J["translations"].begin(); It != J["translations"].end(); ++It) {
        if (!It.value().is_object() || It.value().size() > 1024) return Fail();
        auto& Table = New.Translations[It.key()];
        for (auto T = It.value().begin(); T != It.value().end(); ++T) {
            std::string S;
            if (!String(T.value(), S)) return Fail();
            Table[T.key()] = std::move(S);
        }
    }
    if (!New.Validate(Error)) return false;
    Out = std::move(New);
    Error.clear();
    return true;
}
bool FWidgetBlueprint::Save(const std::string& Path, std::string& Error) const {
    const auto Json = ToJson();
    if (Json.empty()) {
        Error = "Document is invalid or exceeds 2 MiB";
        return false;
    }
    if (!FPlatformFile::WriteFile(LString(Path.c_str()),
                                  reinterpret_cast<const uint8*>(Json.data()),
                                  static_cast<int64>(Json.size()))) {
        Error = "Cannot save UI document";
        return false;
    }
    Error.clear();
    return true;
}
bool FWidgetBlueprint::Load(const std::string& Path, FWidgetBlueprint& Out, std::string& Error) {
    const auto Size = FPlatformFile::FileSize(LString(Path.c_str()));
    if (Size <= 0 || Size > static_cast<int64>(MaxBytes)) {
        Error = "UI document is missing or exceeds 2 MiB";
        return false;
    }
    TArray<uint8> Bytes;
    if (!FPlatformFile::ReadFile(LString(Path.c_str()), Bytes) || Bytes.IsEmpty()) {
        Error = "Cannot read UI document";
        return false;
    }
    return FromJson(std::string(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()), Out,
                    Error);
}
float Evaluate(const FWidgetAnimation& A, float Time) {
    if (A.Keys.empty()) return 0;
    if (!std::isfinite(Time)) Time = 0;
    Time = std::max(0.0f, Time);
    const float End = A.Keys.back().Time;
    if (A.bLoop && End > 0) Time = std::fmod(Time, End);
    if (Time <= A.Keys.front().Time) return A.Keys.front().Value;
    for (std::size_t I = 1; I < A.Keys.size(); ++I)
        if (Time < A.Keys[I].Time) {
            const auto& L = A.Keys[I - 1];
            const auto& R = A.Keys[I];
            return L.Value + (R.Value - L.Value) * (Time - L.Time) / (R.Time - L.Time);
        }
    return A.Keys.back().Value;
}
float GameDPIScale(FVector2 R) {
    return std::clamp(
        std::min(Slate::FiniteNonnegative(R.X), Slate::FiniteNonnegative(R.Y)) / 720.0f, 0.5f,
        4.0f);
}
FRect ResolveAnchors(const FWidgetLayout& L, FRect P) {
    const auto& O = L.Offsets;
    const float W = L.AnchorMin.X == L.AnchorMax.X
                        ? O.W
                        : std::max(0.0f, P.W * (L.AnchorMax.X - L.AnchorMin.X) - O.X - O.W);
    const float H = L.AnchorMin.Y == L.AnchorMax.Y
                        ? O.H
                        : std::max(0.0f, P.H * (L.AnchorMax.Y - L.AnchorMin.Y) - O.Y - O.H);
    return {P.X + P.W * L.AnchorMin.X + O.X - W * L.Alignment.X,
            P.Y + P.H * L.AnchorMin.Y + O.Y - H * L.Alignment.Y, W, H};
}
FWidgetBlueprint FWidgetBlueprint::MainMenu() {
    FWidgetBlueprint D;
    D.Nodes.push_back(Node(1, 0, EWidgetKind::Canvas, "Root", {}));
    auto Title = Node(2, 1, EWidgetKind::Text, "Title", {0, -170, 600, 80});
    Title.Text = "LSG GAME";
    Title.FontSize = 56;
    Title.TextKey = "menu.title";
    Title.Layout.AnchorMin = Title.Layout.AnchorMax = {.5f, .5f};
    Title.Layout.Alignment = {.5f, .5f};
    D.Nodes.push_back(Title);
    auto Play = Node(3, 1, EWidgetKind::Button, "PlayButton", {0, -40, 360, 76});
    Play.Text = "PLAY";
    Play.TextKey = "menu.play";
    Play.Action = "Play";
    Play.Layout.AnchorMin = Play.Layout.AnchorMax = {.5f, .5f};
    Play.Layout.Alignment = {.5f, .5f};
    D.Nodes.push_back(Play);
    auto Settings = Play;
    Settings.Id = 4;
    Settings.Name = "SettingsButton";
    Settings.Text = "SETTINGS";
    Settings.TextKey = "menu.settings";
    Settings.Action = "Settings";
    Settings.Layout.Offsets.Y = 60;
    D.Nodes.push_back(Settings);
    auto Status = Node(5, 1, EWidgetKind::Text, "Status", {40, 40, 700, 50});
    Status.TextBinding = "Status";
    D.Nodes.push_back(Status);
    D.Translations = {
        {"en", {{"menu.title", "LSG GAME"}, {"menu.play", "PLAY"}, {"menu.settings", "SETTINGS"}}},
        {"hi", {{"menu.title", "मेरा गेम"}, {"menu.play", "खेलें"}, {"menu.settings", "सेटिंग्स"}}},
        {"ar", {{"menu.title", "لعبتي"}, {"menu.play", "العب"}, {"menu.settings", "الإعدادات"}}},
        {"zh", {{"menu.title", "我的游戏"}, {"menu.play", "开始"}, {"menu.settings", "设置"}}}};
    return D;
}
FWidgetBlueprint FWidgetBlueprint::HUD() {
    auto D = MainMenu();
    D.Name = "WBP_HUD";
    D.Nodes.resize(1);
    auto Health = Node(2, 1, EWidgetKind::ProgressBar, "HealthBar", {40, 40, 380, 40});
    Health.ValueBinding = "Health";
    D.Nodes.push_back(Health);
    auto Score = Node(3, 1, EWidgetKind::Text, "Score", {-40, 40, 300, 56});
    Score.TextBinding = "Score";
    Score.Layout.AnchorMin = Score.Layout.AnchorMax = {1, 0};
    Score.Layout.Alignment = {1, 0};
    D.Nodes.push_back(Score);
    auto Action = Node(4, 1, EWidgetKind::Button, "ActionButton", {-48, -48, 200, 100});
    Action.Text = "ACTION";
    Action.Action = "Damage";
    Action.Layout.AnchorMin = Action.Layout.AnchorMax = {1, 1};
    Action.Layout.Alignment = {1, 1};
    D.Nodes.push_back(Action);
    D.Animations.push_back(
        {"HealthPulse", 2, EAnimatedProperty::Value, false, {{0, 1}, {1, .35f}, {2, .75f}}});
    return D;
}
}  // namespace LSG::GameUI
