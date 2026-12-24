#pragma once

#include "ImageView.h"
#include <afxwin.h>
#include <atlimage.h>

class CanvasBuffer
{
public:
    class ScopedDC
    {
    public:
        explicit ScopedDC(CanvasBuffer& buffer);
        ~ScopedDC();

        ScopedDC(const ScopedDC&) = delete;
        ScopedDC& operator=(const ScopedDC&) = delete;

        HDC GetHDC() const noexcept { return m_hdc; }
        CDC* GetCDC() const noexcept { return (m_hdc != nullptr) ? CDC::FromHandle(m_hdc) : nullptr; }

    private:
        CanvasBuffer& m_buffer;
        HDC m_hdc = nullptr;
    };

    CanvasBuffer() = default;
    ~CanvasBuffer() = default;

    CanvasBuffer(const CanvasBuffer&) = delete;
    CanvasBuffer& operator=(const CanvasBuffer&) = delete;

    CanvasBuffer(CanvasBuffer&& other) noexcept;
    CanvasBuffer& operator=(CanvasBuffer&& other) noexcept;

    bool Create(int width, int height, COLORREF fillColor = RGB(255, 255, 255));
    void Clear(COLORREF fillColor = RGB(255, 255, 255));
    CanvasBuffer Clone() const;

    bool LoadFromFile(const CString& filePath);
    bool SaveToFile(const CString& filePath) const;

    bool IsValid() const noexcept;
    int Width() const noexcept;
    int Height() const noexcept;

    ImageView GetImageView();
    ImageView GetConstImageView() const;
    void EnsureOpaqueAlpha();

    void BitBltTo(HDC destDC, int destX = 0, int destY = 0) const;

private:
    CImage m_image;
};
