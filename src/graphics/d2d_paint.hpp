#pragma once
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite_3.h>
#include "graphics_device.hpp"
#include <wrl/client.h>
#include <string>
namespace hengam {
class D2DPaint {
public:
    bool Initialize(GraphicsDevice& device, HINSTANCE instance);
    void Shutdown();
    IDWriteTextFormat* CreateFormat(float size, DWRITE_FONT_WEIGHT weight, DWRITE_TEXT_ALIGNMENT align, DWRITE_PARAGRAPH_ALIGNMENT parAlign);
    void DrawText(ID2D1DeviceContext* ctx, const std::wstring& text, IDWriteTextFormat* format, D2D1_RECT_F rect, D2D1_COLOR_F color);
    void FillRoundedRect(ID2D1DeviceContext* ctx, D2D1_RECT_F rect, float radius, D2D1_COLOR_F color);
    void DrawRoundedRect(ID2D1DeviceContext* ctx, D2D1_RECT_F rect, float radius, D2D1_COLOR_F color, float strokeWidth);
    void DrawLine(ID2D1DeviceContext* ctx, D2D1_POINT_2F a, D2D1_POINT_2F b, D2D1_COLOR_F color, float width);
    D2D1_SIZE_F MeasureText(ID2D1DeviceContext* ctx, const std::wstring& text, IDWriteTextFormat* format, float maxWidth);
    IDWriteFactory* WriteFactory() const { return writeFactory_.Get(); }
private:
    bool LoadEmbeddedFont(HINSTANCE instance);
    bool SelectFamily(IDWriteFontCollection* fonts);
    Microsoft::WRL::ComPtr<IDWriteInMemoryFontFileLoader> loader_;
    std::wstring name_ = L"Segoe UI";
    Microsoft::WRL::ComPtr<IDWriteFactory> writeFactory_;
    Microsoft::WRL::ComPtr<IDWriteFontCollection> fontCollection_;
};
}  // namespace hengam
