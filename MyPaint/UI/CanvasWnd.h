#pragma once

#include "../Core/CanvasBuffer.h"
#include "../Core/HistoryManager.h"
#include "../Core/PaintTypes.h"
#include "../Processing/VisionTypes.h"
#include "../Tools/FillTool.h"
#include "../Tools/FreehandTool.h"
#include "../Tools/ITool.h"
#include "../Tools/ShapeTool.h"
#include <afxwin.h>
#include <functional>
#include <vector>

class CanvasWnd : public CWnd
{
public:
    CanvasWnd();
    ~CanvasWnd() override = default;

    BOOL CreateCanvas(CWnd* parent, const CRect& rect, UINT controlId);

    void SetTool(ToolType tool);
    void SetColor(COLORREF color);
    void SetStrokeWidth(int width);
    const PaintSettings& GetSettings() const noexcept { return m_settings; }

    bool Undo();
    bool Redo();
    bool CanUndo() const noexcept { return m_history.CanUndo(); }
    bool CanRedo() const noexcept { return m_history.CanRedo(); }

    void ClearCanvas();
    bool OpenImage(const CString& filePath);
    bool SaveImage(const CString& filePath) const;
    void CancelCurrentOperation();
    void OnShiftKeyStateChanged(bool shiftPressed);

    bool UpdateVisionPreview(const Processing::PipelineConfig& config);
    void ClearVisionPreview();
    bool CommitVisionPreview(bool includeOverlay = true);
    bool IsVisionPreviewActive() const noexcept { return m_visionPreviewActive; }

    int CanvasWidth() const noexcept { return m_buffer.Width(); }
    int CanvasHeight() const noexcept { return m_buffer.Height(); }

    void SetStateChangedCallback(std::function<void()> callback);
    void SetCursorMovedCallback(std::function<void(int, int, bool)> callback);
    void SetVisionUpdatedCallback(std::function<void(const Processing::PipelineResult&)> callback);

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
    afx_msg void OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags);
    afx_msg void OnCaptureChanged(CWnd* pWnd);

    DECLARE_MESSAGE_MAP()

private:
    static constexpr int kCanvasMargin = 10;

    ITool* ResolveTool(ToolType tool) noexcept;
    CPoint ScreenToCanvas(CPoint screenPt) const noexcept;
    void CancelActiveToolDrag();
    bool ShouldRenderVisionOverlay() const noexcept;
    static void RenderBlobOverlays(
        CDC& dc,
        const std::vector<Processing::BlobFeature>& blobs);
    void UpdateScrollBars();
    void NotifyStateChanged();
    void NotifyCursorMoved(CPoint canvasPt);
    void NotifyVisionUpdated(const Processing::PipelineResult& result);

    CanvasBuffer m_buffer;
    HistoryManager m_history;
    PaintSettings m_settings;

    FreehandTool m_freehandTool;
    ShapeTool m_shapeTool;
    FillTool m_fillTool;
    ITool* m_activeTool = nullptr;

    CanvasBuffer m_visionPreviewBuffer;
    Processing::PipelineConfig m_visionConfig;
    std::vector<Processing::BlobFeature> m_detectedBlobs;
    bool m_visionPreviewActive = false;
    bool m_hasVisionPreviewImage = false;

    int m_scrollX = 0;
    int m_scrollY = 0;

    std::function<void()> m_onStateChanged;
    std::function<void(int, int, bool)> m_onCursorMoved;
    std::function<void(const Processing::PipelineResult&)> m_onVisionUpdated;
};
