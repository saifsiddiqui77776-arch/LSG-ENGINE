#include "GameUI.h"

#include <cstdio>

namespace LSG::GameUI {
using namespace Slate;
namespace {
class SGameText : public STextBlock {
   public:
    float FontSize = 28;

   protected:
    FVector2 ComputeDesiredSize() override {
        if (auto* Service = FSlateText::Get()) return Service->Shape(GetText(), FontSize).Size;
        return {static_cast<float>(GetText().size()) * FontSize * .55f, FontSize * 1.4f};
    }
    void OnPaint(FDrawList& Out) const override {
        AddText(Out, Geometry.Bounds, GetText());
        Out.back().FontSize = FontSize;
    }
};
class SGamePanel : public SPanel {
   public:
    EWidgetKind Kind = EWidgetKind::Canvas;
    std::map<std::uint32_t, FWidgetLayout> Layouts;
    std::vector<std::uint32_t> Ids;
    void Add(std::uint32_t Id, FWidget Child, FWidgetLayout Layout) {
        if (AddSlot(FSlot{.Widget = std::move(Child)})) {
            Ids.push_back(Id);
            Layouts[Id] = Layout;
        }
    }

   protected:
    FVector2 ComputeDesiredSize() override { return {240, 120}; }
    void OnArrange() override {
        float X = Geometry.Bounds.X, Y = Geometry.Bounds.Y;
        int Rows = 1, Columns = 1;
        for (const auto& [Id, L] : Layouts) {
            (void)Id;
            Rows = std::max(Rows, L.Row + 1);
            Columns = std::max(Columns, L.Column + 1);
        }
        for (std::size_t I = 0; I < Slots.size(); ++I) {
            const auto& L = Layouts.at(Ids[I]);
            auto B = Geometry.Bounds;
            if (Kind == EWidgetKind::Canvas)
                B = ResolveAnchors(L, B);
            else if (Kind == EWidgetKind::HorizontalBox) {
                B.X = X;
                B.W = L.Offsets.W;
                X += B.W;
            } else if (Kind == EWidgetKind::VerticalBox) {
                B.Y = Y;
                B.H = L.Offsets.H;
                Y += B.H;
            } else if (Kind == EWidgetKind::Grid) {
                B.W /= Columns;
                B.H /= Rows;
                B.X += L.Column * B.W;
                B.Y += L.Row * B.H;
            }
            ArrangeSlot(Slots[I], B);
        }
    }
};
class SGameEdit : public SEditableTextBox {
   public:
    float FontSize = 28;

   protected:
    void OnPaint(FDrawList& Out) const override {
        const auto Start = Out.size();
        PaintEditable(Out);
        for (std::size_t I = Start; I < Out.size(); ++I)
            if (Out[I].Type == EDrawType::Text) Out[I].FontSize = FontSize;
    }
};
std::string AsText(const FUIValue& V) {
    if (const auto* S = std::get_if<std::string>(&V)) return *S;
    if (const auto* B = std::get_if<bool>(&V)) return *B ? "true" : "false";
    char Buffer[32];
    std::snprintf(Buffer, sizeof(Buffer), "%.3g", static_cast<double>(std::get<float>(V)));
    return Buffer;
}
float AsNumber(const FUIValue& V, float Fallback) {
    if (const auto* N = std::get_if<float>(&V))
        return std::isfinite(*N) ? std::clamp(*N, 0.0f, 1.0f) : Fallback;
    if (const auto* B = std::get_if<bool>(&V)) return *B ? 1.0f : 0.0f;
    return Fallback;
}
std::string ValueKey(const FWidgetNode& N) {
    return N.ValueBinding.empty() ? "@widget-value/" + std::to_string(N.Id) : N.ValueBinding;
}
std::string TextKey(const FWidgetNode& N) {
    return N.TextBinding.empty() ? "@widget-text/" + std::to_string(N.Id) : N.TextBinding;
}
}  // namespace
FGameUI::FGameUI() : Data(std::make_shared<FGameUIData>()) {}
bool FGameUI::SetBlueprint(const FWidgetBlueprint& Value, std::string& Error) {
    if (!Value.Validate(Error)) return false;
    Application.SetRoot({});
    Entries.clear();
    Blueprint = Value;
    StopAnimation();
    std::erase_if(Data->Fields,
                  [](const auto& Pair) { return Pair.first.starts_with("@widget-"); });
    std::weak_ptr<FGameUIData> Weak = Data;
    for (const auto& N : Blueprint.Nodes) {
        FEntry E;
        E.Box = std::make_shared<SBox>();
        E.Box->SetSize({N.Layout.Offsets.W, N.Layout.Offsets.H});
        auto MakeLabel = [&] {
            auto T = std::make_shared<SGameText>();
            T->FontSize = N.FontSize;
            T->SetText(N.Text);
            E.Label = T;
            return T;
        };
        if (IsPanel(N.Kind) && N.Kind != EWidgetKind::ScrollBox) {
            auto P = std::make_shared<SGamePanel>();
            P->Kind = N.Kind;
            E.Widget = P;
        } else if (N.Kind == EWidgetKind::ScrollBox)
            E.Widget = std::make_shared<SScrollBox>();
        else if (N.Kind == EWidgetKind::Text)
            E.Widget = MakeLabel();
        else if (N.Kind == EWidgetKind::Button) {
            auto B = std::make_shared<SButton>();
            B->SetContent(MakeLabel());
            B->SetOnClicked([Weak, Action = N.Action] {
                if (auto S = Weak.lock(); S && S->OnAction && !Action.empty()) S->OnAction(Action);
            });
            E.Widget = B;
        } else if (N.Kind == EWidgetKind::Image) {
            auto I = std::make_shared<SImage>();
            I->SetImage(N.Image, {N.Layout.Offsets.W, N.Layout.Offsets.H});
            E.Widget = I;
        } else if (N.Kind == EWidgetKind::ProgressBar)
            E.Widget = std::make_shared<SProgressBar>();
        else if (N.Kind == EWidgetKind::Slider) {
            auto S = std::make_shared<SSlider>();
            if (N.ValueBinding.empty()) Data->Fields[ValueKey(N)] = N.Value;
            S->OnChanged = [Weak, Key = ValueKey(N)](float V) {
                if (auto D = Weak.lock()) D->Fields[Key] = V;
            };
            E.Widget = S;
        } else if (N.Kind == EWidgetKind::CheckBox) {
            auto C = std::make_shared<SCheckBox>();
            C->SetContent(MakeLabel());
            if (N.ValueBinding.empty()) Data->Fields[ValueKey(N)] = N.Value;
            C->OnChanged = [Weak, Key = ValueKey(N)](bool V) {
                if (auto D = Weak.lock()) D->Fields[Key] = V;
            };
            E.Widget = C;
        } else if (N.Kind == EWidgetKind::TextBox) {
            auto T = std::make_shared<SGameEdit>();
            T->FontSize = N.FontSize;
            T->SetText(N.Text);
            if (N.TextBinding.empty()) Data->Fields[TextKey(N)] = N.Text;
            T->OnChanged = [Weak, Key = TextKey(N)](const std::string& V) {
                if (auto D = Weak.lock()) D->Fields[Key] = V;
            };
            E.Widget = T;
        } else if (N.Kind == EWidgetKind::ListView) {
            auto L = std::make_shared<SListView>();
            std::vector<FListItem> Items;
            std::uint64_t Id = 1;
            for (const auto& Text : N.Items) Items.push_back({Id++, Text, 0, false, false});
            L->SetItems(std::move(Items));
            L->SetRowHeight(std::max(40.0f, N.FontSize * 1.5f));
            L->OnSelectionChanged = [Weak, Action = N.Action](std::uint64_t) {
                if (auto D = Weak.lock(); D && D->OnAction && !Action.empty()) D->OnAction(Action);
            };
            E.Widget = L;
        }
        check(E.Widget);
        E.Box->SetContent(E.Widget);
        Entries[N.Id] = std::move(E);
    }
    std::uint32_t RootId = 0;
    for (const auto& N : Blueprint.Nodes) {
        if (!N.Parent) {
            RootId = N.Id;
            continue;
        }
        const auto* P = Blueprint.Find(N.Parent);
        auto& Parent = Entries.at(N.Parent);
        auto& Child = Entries.at(N.Id);
        if (P->Kind == EWidgetKind::ScrollBox)
            std::static_pointer_cast<SScrollBox>(Parent.Widget)->SetContent(Child.Box);
        else if (P->Kind == EWidgetKind::Button) {
            std::static_pointer_cast<SButton>(Parent.Widget)->SetContent(Child.Box);
            Parent.Label.reset();
        } else
            std::static_pointer_cast<SGamePanel>(Parent.Widget)->Add(N.Id, Child.Box, N.Layout);
    }
    SafeRoot = std::make_shared<SBox>();
    SafeRoot->SetContent(Entries.at(RootId).Box);
    Application.SetRoot(SafeRoot);
    return true;
}
Slate::FWidget FGameUI::GetWidget(std::uint32_t Id) const {
    const auto I = Entries.find(Id);
    return I == Entries.end() ? FWidget{} : I->second.Widget;
}
void FGameUI::Frame(FVector2 Resolution, FMargin Insets, double Delta, FDrawList& Out) {
    if (!SafeRoot) {
        Out.clear();
        return;
    }
    DPIScale = GameDPIScale(Resolution);
    LogicalSize = {FiniteNonnegative(Resolution.X) / DPIScale,
                   FiniteNonnegative(Resolution.Y) / DPIScale};
    Insets.Left = std::min(FiniteNonnegative(Insets.Left) / DPIScale, LogicalSize.X);
    Insets.Right =
        std::min(FiniteNonnegative(Insets.Right) / DPIScale, LogicalSize.X - Insets.Left);
    Insets.Top = std::min(FiniteNonnegative(Insets.Top) / DPIScale, LogicalSize.Y);
    Insets.Bottom =
        std::min(FiniteNonnegative(Insets.Bottom) / DPIScale, LogicalSize.Y - Insets.Top);
    SafeRoot->SetPadding(Insets);
    if (bPlaying && std::isfinite(Delta) && Delta > 0)
        Time = std::min(86400.0f, Time + static_cast<float>(std::min(Delta, 1.0)));
    for (const auto& N : Blueprint.Nodes) {
        auto& E = Entries.at(N.Id);
        auto Layout = N.Layout;
        float Value = N.Value;
        if (auto I = Data->Fields.find(ValueKey(N)); I != Data->Fields.end())
            Value = AsNumber(I->second, Value);
        for (const auto& A : Blueprint.Animations)
            if (A.Name == ActiveAnimation && A.Target == N.Id) {
                const float V = Evaluate(A, Time);
                if (A.Property == EAnimatedProperty::X)
                    Layout.Offsets.X = V;
                else if (A.Property == EAnimatedProperty::Y)
                    Layout.Offsets.Y = V;
                else
                    Value = V;
            }
        if (N.Parent && Blueprint.Find(N.Parent)->Kind != EWidgetKind::ScrollBox &&
            Blueprint.Find(N.Parent)->Kind != EWidgetKind::Button)
            std::static_pointer_cast<SGamePanel>(Entries.at(N.Parent).Widget)->Layouts[N.Id] =
                Layout;
        std::string Text = N.Text;
        if (auto L = Blueprint.Translations.find(Locale); L != Blueprint.Translations.end())
            if (auto T = L->second.find(N.TextKey); T != L->second.end()) Text = T->second;
        if (auto I = Data->Fields.find(N.TextBinding);
            !N.TextBinding.empty() && I != Data->Fields.end())
            Text = AsText(I->second);
        if (N.Kind == EWidgetKind::TextBox && N.TextBinding.empty())
            if (auto I = Data->Fields.find(TextKey(N)); I != Data->Fields.end())
                Text = AsText(I->second);
        if (Text.size() > 4096) Text = N.Text;
        if (E.Label && E.Label->GetText() != Text) E.Label->SetText(Text);
        if (N.Kind == EWidgetKind::TextBox) {
            auto Edit = std::static_pointer_cast<SEditableTextBox>(E.Widget);
            if (!Edit->IsFocused() && Edit->GetText() != Text) Edit->SetText(Text);
        }
        if (N.Kind == EWidgetKind::ProgressBar)
            std::static_pointer_cast<SProgressBar>(E.Widget)->SetValue(Value);
        if (N.Kind == EWidgetKind::Slider)
            std::static_pointer_cast<SSlider>(E.Widget)->SetValue(Value);
        if (N.Kind == EWidgetKind::CheckBox)
            std::static_pointer_cast<SCheckBox>(E.Widget)->SetChecked(Value >= .5f);
        bool bVisible = N.bVisible;
        if (auto I = Data->Fields.find(N.VisibleBinding);
            !N.VisibleBinding.empty() && I != Data->Fields.end())
            bVisible = AsNumber(I->second, bVisible ? 1 : 0) >= .5f;
        E.Box->SetVisibility(bVisible ? EVisibility::Visible : EVisibility::Collapsed);
        E.Box->SetEnabled(N.bEnabled);
    }
    Application.Frame(LogicalSize, Delta, Out);
}
bool FGameUI::RouteEvent(FUIEvent Event) {
    Event.Position.X /= DPIScale;
    Event.Position.Y /= DPIScale;
    return Application.RouteEvent(std::move(Event));
}
std::uint32_t FGameUI::Pick(FVector2 Position) const {
    const auto Path = Application.HitTest(Position);
    for (auto I = Path.rbegin(); I != Path.rend(); ++I)
        for (const auto& [Id, E] : Entries)
            if (E.Widget == *I || E.Box == *I) return Id;
    return 0;
}
bool FGameUI::PlayAnimation(const std::string& Name) {
    for (const auto& A : Blueprint.Animations)
        if (A.Name == Name) {
            ActiveAnimation = Name;
            Time = 0;
            bPlaying = true;
            return true;
        }
    return false;
}
void FGameUI::SeekAnimation(float Seconds) {
    Time = std::isfinite(Seconds) ? std::clamp(Seconds, 0.0f, 600.0f) : 0;
}
}  // namespace LSG::GameUI
