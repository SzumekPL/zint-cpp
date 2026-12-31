#ifdef _WIN32
#include <windows.h> // without NOMINMAX on purpose: its min/max macros must not break zint.hpp
#endif
#include <zint.hpp>

int main()
{
    zint::QrOptions qr;
    qr.level = zint::QrOptions::Level::H;
    const auto code = zint::encode(zint::Symbology::QrCode, "https://example.com", qr);
    if (!code || !code->warnings().empty())
        return 1;
    const auto svg = code->svg();
    const auto bitmap = code->bitmap();
    return svg && bitmap && bitmap->width == 2 * (code->width() + 8) ? 0 : 1; // 4 modules of quiet zone at each side
}
