#include "pch.h"
#include "HistoryManager.h"

#include <utility>

HistoryManager::HistoryManager(std::size_t maxSteps)
    : m_maxSteps(maxSteps > 0 ? maxSteps : 1u)
{
}

void HistoryManager::PushSnapshot(const CanvasBuffer& current)
{
    if (!current.IsValid())
    {
        return;
    }

    CanvasBuffer snapshot = current.Clone();
    if (!snapshot.IsValid())
    {
        return;
    }

    m_undoStack.push_back(std::move(snapshot));
    if (m_undoStack.size() > m_maxSteps)
    {
        m_undoStack.pop_front();
    }

    m_redoStack.clear();
}

bool HistoryManager::CanUndo() const noexcept
{
    return !m_undoStack.empty();
}

bool HistoryManager::CanRedo() const noexcept
{
    return !m_redoStack.empty();
}

bool HistoryManager::Undo(CanvasBuffer& current)
{
    if (!CanUndo() || !current.IsValid())
    {
        return false;
    }

    CanvasBuffer redoSnapshot = current.Clone();
    if (!redoSnapshot.IsValid())
    {
        return false;
    }

    m_redoStack.push_back(std::move(redoSnapshot));
    if (m_redoStack.size() > m_maxSteps)
    {
        m_redoStack.pop_front();
    }

    current = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    return true;
}

bool HistoryManager::Redo(CanvasBuffer& current)
{
    if (!CanRedo() || !current.IsValid())
    {
        return false;
    }

    CanvasBuffer undoSnapshot = current.Clone();
    if (!undoSnapshot.IsValid())
    {
        return false;
    }

    m_undoStack.push_back(std::move(undoSnapshot));
    if (m_undoStack.size() > m_maxSteps)
    {
        m_undoStack.pop_front();
    }

    current = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    return true;
}

void HistoryManager::Clear()
{
    m_undoStack.clear();
    m_redoStack.clear();
}
