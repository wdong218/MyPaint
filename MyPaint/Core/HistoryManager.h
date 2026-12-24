#pragma once

#include "CanvasBuffer.h"
#include <cstddef>
#include <deque>

class HistoryManager
{
public:
    explicit HistoryManager(std::size_t maxSteps = 40);

    void PushSnapshot(const CanvasBuffer& current);
    bool CanUndo() const noexcept;
    bool CanRedo() const noexcept;

    bool Undo(CanvasBuffer& current);
    bool Redo(CanvasBuffer& current);
    void Clear();

private:
    std::deque<CanvasBuffer> m_undoStack;
    std::deque<CanvasBuffer> m_redoStack;
    std::size_t m_maxSteps;
};
