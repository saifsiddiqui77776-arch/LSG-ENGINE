#pragma once

#include "Controls.h"

#include <limits>
#include <unordered_map>

namespace LSG::Slate {
struct FListItem {
    std::uint64_t Id = 0;
    std::string Label;
    std::size_t Depth = 0;
    bool bHasChildren = false, bExpanded = false;
};
/** Fixed-height virtualization. Widget allocation is bounded by viewport + overscan. */
class SListView : public SWidget {
public:
    void SetItems(std::vector<FListItem> Values);
    void SetRowHeight(float Value);
    void SetScrollOffset(float Value);
    float GetScrollOffset() const { return Offset; }
    std::size_t GetItemCount() const { return Items.size(); }
    std::size_t GetLiveRowCount() const { return Rows.size(); }
    std::size_t GetCreatedRowCount() const { return CreatedRows; }
    std::size_t GetFirstVisibleIndex() const { return FirstVisible; }
    std::uint64_t GetSelectedId() const { return SelectedId; }
    bool IsFocusable() const override { return true; }
    std::vector<FWidget> GetChildren() const override { return CollectRows(); }
    FReply OnEvent(const FUIEvent& Event) override { return HandleList(Event); }
    void SetRowFactory(std::function<FWidget()> Factory, std::function<void(FWidget, const FListItem&)> Update);
    std::function<void(std::uint64_t)> OnSelectionChanged;
    std::string GetTypeName() const override { return "SListView"; }
protected:
    std::vector<FListItem> Items;
    float RowHeight = 32, Offset = 0;
    std::size_t ColumnCount = 1;
    std::uint64_t SelectedId = std::numeric_limits<std::uint64_t>::max();
    virtual void Activate(std::size_t Index) { Select(Index); }
    FVector2 ComputeDesiredSize() override { return {260, 240}; }
    void OnArrange() override { ArrangeRows(); }
    void OnPaint(FDrawList& Out) const override { PaintRows(Out); }
    void ArrangeRows();
    void PaintRows(FDrawList& Out) const;
    std::vector<FWidget> CollectRows() const;
    FReply HandleList(const FUIEvent& Event);
private:
    struct FRow { FWidget Widget; std::size_t Index = std::numeric_limits<std::size_t>::max(); };
    std::vector<FRow> Rows;
    std::function<FWidget()> Factory;
    std::function<void(FWidget, const FListItem&)> UpdateRow;
    std::size_t FirstVisible = 0, CreatedRows = 0;
    bool bDragging = false, bMoved = false;
    float StartY = 0, LastY = 0;
    void ClampOffset();
    void Select(std::size_t Index);
};
struct FTreeItem {
    std::uint64_t Id = 0;
    std::string Label;
    std::vector<std::uint64_t> Children;
};
class STreeView : public SListView {
public:
    bool SetTree(std::vector<FTreeItem> Nodes, std::vector<std::uint64_t> RootIds);
    void SetExpanded(std::uint64_t Id, bool bValue);
    bool IsExpanded(std::uint64_t Id) const;
    FReply OnEvent(const FUIEvent& Event) override { return HandleTree(Event); }
    std::string GetTypeName() const override { return "STreeView"; }
protected:
    void Activate(std::size_t Index) override { ActivateTree(Index); }
private:
    void ActivateTree(std::size_t Index);
    FReply HandleTree(const FUIEvent& Event);
    std::unordered_map<std::uint64_t, FTreeItem> Nodes;
    std::unordered_map<std::uint64_t, bool> Expanded;
    std::vector<std::uint64_t> Roots;
    void Rebuild();
};
class STileView : public SListView {
public:
    void SetTileWidth(float Value) { CheckThread(); TileWidth = std::max(1.0f, FiniteNonnegative(Value)); Invalidate(); }
    std::string GetTypeName() const override { return "STileView"; }
protected:
    void OnArrange() override { ArrangeTiles(); }
private:
    void ArrangeTiles();
    float TileWidth = 120;
};
} // namespace LSG::Slate
