#include "Commands.h"

namespace LSG::Slate {
bool FUICommandList::Register(FUICommandInfo Command) {
    if (Command.Name.empty() || Find(Command.Name)) return false;
    if (Command.Chord.Key != EKey::None) for (const auto& C : Commands)
        if (C.Chord.Key == Command.Chord.Key && C.Chord.bShift == Command.Chord.bShift &&
            C.Chord.bControl == Command.Chord.bControl && C.Chord.bAlt == Command.Chord.bAlt) return false;
    Commands.push_back(std::move(Command)); return true;
}
bool FUICommandList::Rebind(const std::string& Name, FInputChord Chord) {
    if (!Find(Name)) return false;
    for (const auto& C : Commands) if (C.Name != Name && Chord.Key != EKey::None && C.Chord.Key == Chord.Key &&
        C.Chord.bShift == Chord.bShift && C.Chord.bControl == Chord.bControl && C.Chord.bAlt == Chord.bAlt) return false;
    for (auto& C : Commands) if (C.Name == Name) { C.Chord = Chord; return true; }
    return false;
}
const FUICommandInfo* FUICommandList::Find(const std::string& Name) const {
    for (const auto& Command : Commands) if (Command.Name == Name) return &Command;
    return nullptr;
}
bool FUICommandList::Execute(const std::string& Name) const {
    const auto* Found = Find(Name);
    if (!Found) return false;
    // Predicates and actions may register commands and reallocate the list.
    const auto Command = *Found;
    if (!Command.Execute || (Command.CanExecute && !Command.CanExecute())) return false;
    Command.Execute(); return true;
}
bool FUICommandList::Process(const FUIEvent& E) const {
    for (const auto& Command : Commands) if (Command.Chord.Key != EKey::None && Command.Chord.Matches(E)) return Execute(Command.Name);
    return false;
}
namespace {
class SCommandButton : public SButton {
public:
    void Initialize(std::shared_ptr<FUICommandList> InCommands, const std::string& InName) {
        Commands = std::move(InCommands); Name = InName;
        const auto* Command = Commands->Find(Name); if (!Command) return;
        SetText(Command->Label); SetOnClicked([this] { Commands->Execute(Name); });
    }
    void Tick(double) override {
        CheckThread(); const auto* Found = Commands->Find(Name);
        if (!Found) { SetEnabled(false); return; }
        const auto C = *Found;
        const bool bNew = !C.CanExecute || C.CanExecute();
        if (bNew != IsEnabled()) SetEnabled(bNew);
        const bool bNewChecked = C.IsChecked && C.IsChecked();
        if (bChecked != bNewChecked) { bChecked = bNewChecked; Invalidate(); }
    }
protected:
    void OnPaint(FDrawList& Out) const override {
        SButton::OnPaint(Out);
        if (bChecked) AddRect(Out, {Geometry.Bounds.X, Geometry.Bounds.Y, 5, Geometry.Bounds.H}, {0.2f, 0.8f, 0.5f, 1});
    }
private:
    std::shared_ptr<FUICommandList> Commands;
    std::string Name;
    bool bChecked = false;
};
FWidget MakeCommandButton(const std::shared_ptr<FUICommandList>& Commands, const std::string& Name) {
    if (!Commands || !Commands->Find(Name)) return {};
    auto Button = std::make_shared<SCommandButton>(); Button->Initialize(Commands, Name); return Button;
}
}
FWidget FMenuBuilder::Build() const {
    auto Box = std::make_shared<SVerticalBox>();
    for (const auto& Name : Entries) if (auto Button = MakeCommandButton(Commands, Name)) Box->AddSlot(FSlot{.Widget = Button});
    return Box;
}
FWidget FToolBarBuilder::Build() const {
    auto Box = std::make_shared<SHorizontalBox>();
    for (const auto& Name : Entries) if (auto Button = MakeCommandButton(Commands, Name)) Box->AddSlot(FSlot{.Widget = Button, .Padding = FMargin(2)});
    return Box;
}
float FCurveHandle::Evaluate(double Time) const {
    float T = static_cast<float>(std::clamp((Time - Start) / std::max(0.000001, Duration), 0.0, 1.0));
    if (Ease == ECurveEase::In) T *= T;
    else if (Ease == ECurveEase::Out) T = 1 - (1 - T) * (1 - T);
    else if (Ease == ECurveEase::InOut) T = T * T * (3 - 2 * T);
    return T;
}
FCurveHandle FCurveSequence::AddCurve(double Start, double Length, ECurveEase Ease) {
    Start = std::isfinite(Start) ? std::max(0.0, Start) : 0;
    Length = std::isfinite(Length) ? std::max(0.000001, Length) : 1;
    Duration = std::max(Duration, Start + Length); return {Start, Length, Ease};
}
void FCurveSequence::Tick(double Delta) {
    if (!bPlaying || !std::isfinite(Delta) || Delta < 0) return;
    Time += Delta;
    if (Time >= Duration) {
        if (bLoop && Duration > 0) Time = std::fmod(Time, Duration);
        else { Time = Duration; bPlaying = false; }
    }
}
} // namespace LSG::Slate
