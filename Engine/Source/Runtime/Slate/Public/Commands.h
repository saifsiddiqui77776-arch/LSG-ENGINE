#pragma once

#include "Controls.h"

#include <unordered_map>

namespace LSG::Slate {
struct FInputChord {
    EKey Key = EKey::None;
    bool bShift = false, bControl = false, bAlt = false;
    bool Matches(const FUIEvent& E) const { return E.Type == EEventType::KeyDown && E.Key == Key && E.bShift == bShift && E.bControl == bControl && E.bAlt == bAlt; }
};
struct FUICommandInfo {
    std::string Name, Label;
    FInputChord Chord;
    std::function<void()> Execute;
    std::function<bool()> CanExecute;
    std::function<bool()> IsChecked;
};
class FUICommandList {
public:
    bool Register(FUICommandInfo Command);
    bool Execute(const std::string& Name) const;
    bool Process(const FUIEvent& Event) const;
    const FUICommandInfo* Find(const std::string& Name) const;
    /** Rejects conflicting chords; None explicitly unbinds a command. */
    bool Rebind(const std::string& Name, FInputChord Chord);
    const std::vector<FUICommandInfo>& GetCommands() const { return Commands; }
private:
    std::vector<FUICommandInfo> Commands;
};
class FMenuBuilder {
public:
    explicit FMenuBuilder(std::shared_ptr<FUICommandList> InCommands) : Commands(std::move(InCommands)) {}
    void AddMenuEntry(std::string Name) { Entries.push_back(std::move(Name)); }
    FWidget Build() const;
private:
    std::shared_ptr<FUICommandList> Commands;
    std::vector<std::string> Entries;
};
class FToolBarBuilder {
public:
    explicit FToolBarBuilder(std::shared_ptr<FUICommandList> InCommands) : Commands(std::move(InCommands)) {}
    void AddToolBarButton(std::string Name) { Entries.push_back(std::move(Name)); }
    FWidget Build() const;
private:
    std::shared_ptr<FUICommandList> Commands;
    std::vector<std::string> Entries;
};
enum class ECurveEase { Linear, In, Out, InOut };
struct FCurveHandle {
    double Start = 0, Duration = 1;
    ECurveEase Ease = ECurveEase::Linear;
    float Evaluate(double Time) const;
};
class FCurveSequence {
public:
    FCurveHandle AddCurve(double Start, double Duration, ECurveEase Ease = ECurveEase::Linear);
    void Play(bool bInLoop = false) { Time = 0; bPlaying = true; bLoop = bInLoop; }
    void Pause() { bPlaying = false; }
    void Tick(double Delta);
    double GetTime() const { return Time; }
    bool IsPlaying() const { return bPlaying; }
private:
    double Time = 0, Duration = 0;
    bool bPlaying = false, bLoop = false;
};
} // namespace LSG::Slate
