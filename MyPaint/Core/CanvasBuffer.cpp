#include "pch.h"
#include "CanvasBuffer.h"
#include "PaintTypes.h"

#include <cstring>

CanvasBuffer::ScopedDC::ScopedDC(CanvasBuffer& buffer)
    : m_buffer(buffer)
{
    if (m_buffer.IsValid())
    {
        m_hdc = m_buffer.m_image.GetDC();
    }
}

CanvasBuffer::ScopedDC::~ScopedDC()
{
    if (m_hdc != nullptr)
    {
        m_buffer.m_image.ReleaseDC();
        m_hdc = nullptr;
    }
}

CanvasBuffer::CanvasBuffer(CanvasBuffer&& other) noexcept
{
    if (!other.m_image.IsNull())
    {
        m_image.Attach(other.m_image.Detach());
    }
}

CanvasBuffer& CanvasBuffer::operator=(CanvasBuffer&& other) noexcept
{
    if (this != &other)
    {
        if (!m_image.IsNull())
        {
            m_image.Destroy();
        }
        if (!other.m_image.IsNull())
        {
            m_image.Attach(other.m_image.Detach());
        }
    }
    return *this;
}

bool CanvasBuffer::Create(int width, int height, COLORREF fillColor)
{
    if (width <= 0 || height <= 0)
    {
        return false;
    }

    if (!m_image.IsNull())
    {
        m_image.Destroy();
    }

    if (!m_image.Create(width, height, 32))
    {
        return false;
    }

    Clear(fillColor);
    return true;
}

void CanvasBuffer::Clear(COLORREF fillColor)
{
    if (!IsValid())
    {
        return;
    }

    ImageView view = GetImageView();
    if (!view.IsValid())
    {
        return;
    }

    const std::uint32_t bgra = ColorRefToBgra(fillColor, 255u);

    for (int y = 0; y < view.height; ++y)
    {
        std::uint32_t* const row = view.PixelRow32(y);
        for (int x = 0; x < view.width; ++x)
        {
            row[x] = bgra;
        }
    }
}

CanvasBuffer CanvasBuffer::Clone() const
{
    CanvasBuffer copy;
    if (!IsValid())
    {
        return copy;
    }

    if (!copy.m_image.Create(Width(), Height(), 32))
    {
        return copy;
    }

    const ImageView srcView = GetConstImageView();
    ImageView dstView = copy.GetImageView();
    if (!srcView.IsValid() || !dstView.IsValid())
    {
        return copy;
    }

    const std::size_t rowBytes = static_cast<std::size_t>(srcView.width) * 4u;
    for (int y = 0; y < srcView.height; ++y)
    {
        std::memcpy(dstView.RowPtr(y), srcView.RowPtr(y), rowBytes);
    }

    return copy;
}

bool CanvasBuffer::LoadFromFile(const CString& filePath)
{
    CImage loaded;
    if (FAILED(loaded.Load(filePath)))
    {
        return false;
    }

    const int w = loaded.GetWidth();
    const int h = loaded.GetHeight();
    if (w <= 0 || h <= 0)
    {
        return false;
    }

    CanvasBuffer normalized;
    if (!normalized.Create(w, h, RGB(255, 255, 255)))
    {
        return false;
    }

    {
        ScopedDC scopedDc(normalized);
        if (scopedDc.GetHDC() == nullptr)
        {
            return false;
        }
        loaded.Draw(scopedDc.GetHDC(), 0, 0, w, h, 0, 0, w, h);
    }

    normalized.EnsureOpaqueAlpha();
    *this = std::move(normalized);
    return true;
}

bool CanvasBuffer::SaveToFile(const CString& filePath) const
{
    if (!IsValid())
    {
        return false;
    }

    ::GdiFlush();

    CImage exportImage;
    if (!exportImage.Create(Width(), Height(), 24))
    {
        return false;
    }

    HDC destDc = exportImage.GetDC();
    if (destDc == nullptr)
    {
        return false;
    }
    const BOOL bltOk = m_image.BitBlt(destDc, 0, 0, SRCCOPY);
    exportImage.ReleaseDC();
    if (!bltOk)
    {
        return false;
    }

    CString ext;
    const int dotPos = filePath.ReverseFind(L'.');
    if (dotPos >= 0)
    {
        ext = filePath.Mid(dotPos + 1);
        ext.MakeLower();
    }

    GUID formatGuid = Gdiplus::ImageFormatPNG;
    if (ext == L"bmp")
    {
        formatGuid = Gdiplus::ImageFormatBMP;
    }
    else if (ext == L"jpg" || ext == L"jpeg")
    {
        formatGuid = Gdiplus::ImageFormatJPEG;
    }
    else if (ext == L"png")
    {
        formatGuid = Gdiplus::ImageFormatPNG;
    }
    else
    {
        formatGuid = GUID_NULL;
    }

    return SUCCEEDED(exportImage.Save(filePath, formatGuid));
}

bool CanvasBuffer::IsValid() const noexcept
{
    return !m_image.IsNull() && m_image.GetWidth() > 0 && m_image.GetHeight() > 0;
}

int CanvasBuffer::Width() const noexcept
{
    return m_image.IsNull() ? 0 : m_image.GetWidth();
}

int CanvasBuffer::Height() const noexcept
{
    return m_image.IsNull() ? 0 : m_image.GetHeight();
}

ImageView CanvasBuffer::GetImageView()
{
    ImageView view{};
    if (!IsValid())
    {
        return view;
    }

    ::GdiFlush();
    view.bits = static_cast<std::uint8_t*>(m_image.GetBits());
    view.width = m_image.GetWidth();
    view.height = m_image.GetHeight();
    view.pitch = m_image.GetPitch();
    view.bytesPerPixel = m_image.GetBPP() / 8;
    return view;
}

ImageView CanvasBuffer::GetConstImageView() const
{
    ImageView view{};
    if (!IsValid())
    {
        return view;
    }

    ::GdiFlush();
    view.bits = const_cast<std::uint8_t*>(static_cast<const std::uint8_t*>(m_image.GetBits()));
    view.width = m_image.GetWidth();
    view.height = m_image.GetHeight();
    view.pitch = m_image.GetPitch();
    view.bytesPerPixel = m_image.GetBPP() / 8;
    return view;
}

void CanvasBuffer::EnsureOpaqueAlpha()
{
    ImageView view = GetImageView();
    if (!view.IsValid())
    {
        return;
    }

    for (int y = 0; y < view.height; ++y)
    {
        std::uint32_t* const row = view.PixelRow32(y);
        for (int x = 0; x < view.width; ++x)
        {
            row[x] |= 0xFF000000u;
        }
    }
}

void CanvasBuffer::BitBltTo(HDC destDC, int destX, int destY) const
{
    if (!IsValid() || destDC == nullptr)
    {
        return;
    }

    m_image.BitBlt(destDC, destX, destY, SRCCOPY);
}
