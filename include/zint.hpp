#pragma once
// C++17/C++23 RAII wrapper for zint 2.16.0: makes 103 kinds of barcodes as modules, bitmaps, SVG and files.
// encode() gives a Code, a value that never changes; Code::svg(), bitmap(), greyBitmap() and save() draw it.
// Errors carry the ZINT_* code (zint::errc) as std::error_code and the text of zint. All functions are thread-safe.

#include <zint.h>

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace zint {

// Everything up to Bitmap is shared by the C++17 and C++23 variants below: one category object, so error codes
// compare equal in a program that mixes both standards.

// The ZINT_* values: e.code == zint::errc::invalid_check. The first three are warnings, see Code::warnings().
enum class errc {
    text_truncated = ZINT_WARN_HRT_TRUNCATED,
    uses_eci = ZINT_WARN_USES_ECI,
    noncompliant = ZINT_WARN_NONCOMPLIANT,
    too_long = ZINT_ERROR_TOO_LONG, // too short for some symbologies
    invalid_data = ZINT_ERROR_INVALID_DATA,
    invalid_check = ZINT_ERROR_INVALID_CHECK,
    invalid_option = ZINT_ERROR_INVALID_OPTION,
    encoding_problem = ZINT_ERROR_ENCODING_PROBLEM,
    file_access = ZINT_ERROR_FILE_ACCESS,
    memory = ZINT_ERROR_MEMORY, // also: a bitmap over 1 GB
    file_write = ZINT_ERROR_FILE_WRITE,
};

} // namespace zint

template <>
struct std::is_error_code_enum<zint::errc> : std::true_type {};

namespace zint {

// name() "zint". C has a text for each case, not for each code (see Error::message): message() is this table.
inline const std::error_category& category() noexcept
{
    struct Category : std::error_category {
        const char* name() const noexcept override { return "zint"; }
        std::string message(int c) const override
        {
            switch (static_cast<errc>(c)) {
            case errc::text_truncated: return "the human readable text was cut";
            case errc::uses_eci: return "an ECI was added, which some readers do not know";
            case errc::noncompliant: return "the symbol does not comply with its standard";
            case errc::too_long: return "wrong length of the data";
            case errc::invalid_data: return "invalid data";
            case errc::invalid_check: return "wrong check digit";
            case errc::invalid_option: return "invalid option";
            case errc::encoding_problem: return "internal error of zint";
            case errc::file_access: return "cannot open the file";
            case errc::memory: return "out of memory";
            case errc::file_write: return "cannot write the file";
            }
            return "unknown error";
        }
    };
    static const Category c;
    return c;
}

inline std::error_code make_error_code(errc e) noexcept { return {static_cast<int>(e), category()}; }

struct Error {
    std::error_code code; // compare: e.code == zint::errc::too_long
    std::string message;  // the text of zint, like "Error 275: Invalid check digit '8', expecting '9'"
};

// The kinds of barcodes, all that zint has but for its legacy names. Composite ones end with Cc: see CompositeOptions.
enum class Symbology : int {
    Code11 = BARCODE_CODE11,
    C25Standard = BARCODE_C25STANDARD, // 2 of 5 Matrix
    C25Interleaved = BARCODE_C25INTER,
    C25Iata = BARCODE_C25IATA,
    C25DataLogic = BARCODE_C25LOGIC,
    C25Industrial = BARCODE_C25IND,
    Code39 = BARCODE_CODE39,
    Code39Extended = BARCODE_EXCODE39,
    Ean8 = BARCODE_EAN8, // EAN and UPC take an add-on after a plus: "5901234123457+12"
    Ean2AddOn = BARCODE_EAN_2ADDON,
    Ean5AddOn = BARCODE_EAN_5ADDON,
    Ean13 = BARCODE_EAN13,
    Gs1_128 = BARCODE_GS1_128, // always GS1 data: "[01]09501101530003[10]ABC"
    Codabar = BARCODE_CODABAR,
    Code128 = BARCODE_CODE128,
    DeutschePostLeitcode = BARCODE_DPLEIT,
    DeutschePostIdentcode = BARCODE_DPIDENT,
    Code16K = BARCODE_CODE16K,
    Code49 = BARCODE_CODE49,
    Code93 = BARCODE_CODE93,
    Flattermarken = BARCODE_FLAT,
    DataBarOmni = BARCODE_DBAR_OMN,
    DataBarLimited = BARCODE_DBAR_LTD,
    DataBarExpanded = BARCODE_DBAR_EXP, // always GS1 data
    Telepen = BARCODE_TELEPEN,
    UpcA = BARCODE_UPCA,
    UpcAWithCheck = BARCODE_UPCA_CHK, // the last digit is the check digit
    UpcE = BARCODE_UPCE,
    UpcEWithCheck = BARCODE_UPCE_CHK, // the last digit is the check digit
    Postnet = BARCODE_POSTNET,
    MsiPlessey = BARCODE_MSI_PLESSEY,
    Fim = BARCODE_FIM,
    Logmars = BARCODE_LOGMARS,
    Pharmacode = BARCODE_PHARMA,
    Pzn = BARCODE_PZN,
    PharmacodeTwoTrack = BARCODE_PHARMA_TWO,
    CepNet = BARCODE_CEPNET,
    Pdf417 = BARCODE_PDF417,
    Pdf417Compact = BARCODE_PDF417COMP,
    MaxiCode = BARCODE_MAXICODE,
    QrCode = BARCODE_QRCODE,
    Code128WithoutC = BARCODE_CODE128AB,
    AustraliaPost = BARCODE_AUSPOST,
    AustraliaPostReplyPaid = BARCODE_AUSREPLY,
    AustraliaPostRouting = BARCODE_AUSROUTE,
    AustraliaPostRedirection = BARCODE_AUSREDIRECT,
    Isbn = BARCODE_ISBNX,
    Rm4scc = BARCODE_RM4SCC,
    DataMatrix = BARCODE_DATAMATRIX,
    Ean14 = BARCODE_EAN14,
    Vin = BARCODE_VIN,
    CodablockF = BARCODE_CODABLOCKF,
    Nve18 = BARCODE_NVE18, // SSCC-18
    JapanPost = BARCODE_JAPANPOST,
    KoreaPost = BARCODE_KOREAPOST,
    DataBarStacked = BARCODE_DBAR_STK,
    DataBarStackedOmni = BARCODE_DBAR_OMNSTK,
    DataBarExpandedStacked = BARCODE_DBAR_EXPSTK, // always GS1 data
    Planet = BARCODE_PLANET,
    MicroPdf417 = BARCODE_MICROPDF417,
    UspsIntelligentMail = BARCODE_USPS_IMAIL,
    Plessey = BARCODE_PLESSEY,
    TelepenNumeric = BARCODE_TELEPEN_NUM,
    Itf14 = BARCODE_ITF14,
    Kix = BARCODE_KIX,
    Aztec = BARCODE_AZTEC,
    Daft = BARCODE_DAFT,
    Dpd = BARCODE_DPD,
    MicroQr = BARCODE_MICROQR,
    HibcCode128 = BARCODE_HIBC_128,
    HibcCode39 = BARCODE_HIBC_39,
    HibcDataMatrix = BARCODE_HIBC_DM,
    HibcQrCode = BARCODE_HIBC_QR,
    HibcPdf417 = BARCODE_HIBC_PDF,
    HibcMicroPdf417 = BARCODE_HIBC_MICPDF,
    HibcCodablockF = BARCODE_HIBC_BLOCKF,
    HibcAztec = BARCODE_HIBC_AZTEC,
    DotCode = BARCODE_DOTCODE,
    HanXin = BARCODE_HANXIN,
    Mailmark2D = BARCODE_MAILMARK_2D,
    UpuS10 = BARCODE_UPU_S10,
    Mailmark4State = BARCODE_MAILMARK_4S,
    AztecRune = BARCODE_AZRUNE,
    Code32 = BARCODE_CODE32,
    Gs1_128Cc = BARCODE_GS1_128_CC,
    DataBarOmniCc = BARCODE_DBAR_OMN_CC,
    DataBarLimitedCc = BARCODE_DBAR_LTD_CC,
    DataBarExpandedCc = BARCODE_DBAR_EXP_CC,
    UpcACc = BARCODE_UPCA_CC,
    UpcECc = BARCODE_UPCE_CC,
    DataBarStackedCc = BARCODE_DBAR_STK_CC,
    DataBarStackedOmniCc = BARCODE_DBAR_OMNSTK_CC,
    DataBarExpandedStackedCc = BARCODE_DBAR_EXPSTK_CC,
    ChannelCode = BARCODE_CHANNEL,
    CodeOne = BARCODE_CODEONE,
    GridMatrix = BARCODE_GRIDMATRIX,
    UpnQr = BARCODE_UPNQR,
    Ultracode = BARCODE_ULTRA, // in colours
    RectangularMicroQr = BARCODE_RMQR,
    Bc412 = BARCODE_BC412,
    DxFilmEdge = BARCODE_DXFILMEDGE,
    Ean8Cc = BARCODE_EAN8_CC,
    Ean13Cc = BARCODE_EAN13_CC,
};

// Options of one kind of symbol, in place of option_1, option_2 and option_3 of C, which mean something else for each.
// 0 and Auto let zint choose; Off means none (None is a macro in <X11/X.h>). A value that zint cannot use, or options of
// another symbology, are an error.

// QrCode, HibcQrCode. Error correction: L ~7%, M ~15%, Q ~25%, H ~30% of the symbol can be damaged.
struct QrOptions {
    enum class Level { Auto = -1, L = 1, M, Q, H }; // Auto: the highest that fits in the symbol
    Level level = Level::Auto;
    int version = 0; // 1..40, a size of 17 + 4 * version modules
    int mask = -1;   // 0..7, -1: the best one
};

struct MicroQrOptions {
    enum class Level { Auto = -1, L = 1, M, Q }; // M needs version 2, Q version 4
    Level level = Level::Auto;
    int version = 0; // 1..4 for M1..M4
};

struct RectangularMicroQrOptions {
    enum class Level { Auto = -1, M = 2, H = 4 };
    Level level = Level::Auto;
    int version = 0; // 1..32 for R7x43..R17x139, in the order of the standard
};

// DataMatrix, HibcDataMatrix.
struct DataMatrixOptions {
    enum class Shape { Any, Square, AnyWithExtensions }; // the last one: also the long rectangles of DMRE
    Shape shape = Shape::Any;
    int size = 0; // instead of a shape: 1..24 squares 10x10..144x144, 25..30 rectangles 8x18..16x48, 31..48 DMRE
};

// Aztec, HibcAztec. Give the error correction or the size, not both.
struct AztecOptions {
    enum class Correction { Auto = -1, Percent10 = 1, Percent23, Percent36, Percent50 };
    Correction correction = Correction::Auto; // Auto is Percent23
    int size = 0; // 1..4 compact 15x15..27x27, 5..36 full 19x19..151x151; the error correction is what is left
};

// Pdf417, Pdf417Compact, HibcPdf417.
struct Pdf417Options {
    int correction = -1; // 0..8 for 2..512 codewords of error correction, -1: as the standard recommends
    int columns = 0;     // 1..30
    int rows = 0;        // 3..90
};

// MicroPdf417, HibcMicroPdf417.
struct MicroPdf417Options {
    int columns = 0; // 1..4
};

// CodablockF, HibcCodablockF.
struct CodablockOptions {
    int rows = 0;    // 2..44
    int columns = 0; // 9..67
};

// Code16K (2..16 rows) and Code49 (2..8 rows).
struct MinRowsOptions {
    int minRows = 0;
};

// DataBarExpandedStacked. Give one of them.
struct DataBarStackedOptions {
    int columns = 0; // 1..11
    int maxRows = 0; // 2..11
};

// The optional check digit of Code39, Code39Extended, Logmars, Codabar and the C25 ones. Code93 and Plessey always
// have theirs, so there it is Hidden (the default) or Shown.
struct CheckDigitOptions {
    enum class Check { Auto, Off, Hidden, Shown }; // Hidden, Shown: in the human readable text
    Check check = Check::Auto;
};

struct Code11Options {
    int checkDigits = 2; // 0..2
};

struct MsiPlesseyOptions {
    enum class Check { Off, Mod10, Mod10Mod10, Mod11Ibm, Mod11IbmMod10, Mod11Ncr, Mod11NcrMod10 };
    Check check = Check::Off;
    bool shown = true; // in the human readable text
};

// All the Cc symbologies, which need it: a linear code with a 2D part above it, made from the text given to encode().
struct CompositeOptions {
    // The data of the linear code, at most 127 bytes. GS1 data for Gs1_128Cc and DataBarExpanded*Cc: with the same
    // brackets as the text, [ ] or ( ) in both, else it is invalid_data.
    std::string linear;
    enum class Type { Auto, A, B, C }; // C only with Gs1_128Cc
    Type type = Type::Auto;
};

// MaxiCode. Without a postcode it is a plain message (mode 4).
struct MaxiCodeOptions {
    std::string postcode; // of a carrier message (modes 2, 3): up to 9 digits, or up to 6 letters, digits and spaces
    int country = 0;      // ISO 3166-1 numeric, 616 for Poland
    int service = 0;      // class of service, 0..999
    bool moreCorrection = false; // mode 5; not with a postcode
};

struct Options {
    using Specific =
        std::variant<std::monostate, QrOptions, MicroQrOptions, RectangularMicroQrOptions, DataMatrixOptions, AztecOptions,
                     Pdf417Options, MicroPdf417Options, CodablockOptions, MinRowsOptions, DataBarStackedOptions,
                     CheckDigitOptions, Code11Options, MsiPlesseyOptions, CompositeOptions, MaxiCodeOptions>;

    float height = 0; // of the whole symbol in modules, up to 2000, 0: the usual one. Not for matrix codes.
    int eci = 0;      // the character set, for example 26 for UTF-8; 0: zint adds one only if it must, with a warning
    Specific specific;

    Options() = default;
    // So that encode(Symbology::QrCode, text, qrOptions) works.
    template <class T, std::enable_if_t<std::is_constructible_v<Specific, std::in_place_type_t<T>, const T&>, int> = 0>
    Options(const T& options) : specific(std::in_place_type<T>, options)
    {
    }
};

struct Colour {
    std::uint8_t red = 0, green = 0, blue = 0;
};

enum class Rotation { Off = 0, Right90 = 90, UpsideDown = 180, Left90 = 270 };

enum class Border {
    Standard, // only what the symbology asks for, like the box around an ITF-14
    Off,
    Box,
    Bars, // above and below
    TopBar,
};

// How to draw a Code.
struct Style {
    // A module is 2 * scale wide, in pixels or SVG units (MaxiCode: 10 * scale pixels). Up to 200; at least 0.1 in an SVG,
    // 0.5 in a bitmap (MaxiCode 0.2, DotCode 1). Bitmaps are sharp only for multiples of 0.5.
    float scale = 1;
    bool quietZone = true; // the empty margin of the standard, without which many readers do not see the code
    int marginX = 0;       // more empty room at the left and right, in modules, 0..100
    int marginY = 0;       // the same above and below
    Border border = Border::Standard;
    int borderWidth = 2; // of Box, Bars and TopBar, in modules, 1..100
    bool text = true;    // the human readable text, if the code has one; a bitmap needs a scale of 1 or more for it
    bool embedFont = false; // in an SVG: the text looks the same everywhere, for 2 to 18 KB more
    Colour foreground;
    std::optional<Colour> background = Colour{255, 255, 255}; // std::nullopt: transparent, only in SVG and GIF
    Rotation rotation = Rotation::Off;
};

struct Bitmap {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels; // row after row from the top, without padding
};

} // namespace zint

// C++23: std::expected and std::span. Older: the header-only tl::expected and span-lite (which
// itself uses std::span in C++20), fetched by CMake and installed next to this header.
// Each variant opens its own inline namespace, so a program mixing C++17 and C++23 targets gets
// distinct symbols instead of one inline function name with two different return types.
#if __has_include(<version>)
#include <version>
#endif
#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L
#include <expected>
#include <span>
namespace zint { inline namespace cxx23 {
using std::expected;
using std::span;
using std::unexpected;
#else
#include <nonstd/span.hpp>
#include <tl/expected.hpp>
namespace zint { inline namespace cxx17 {
using nonstd::span;
using tl::expected;
using tl::unexpected;
#endif

template <class T>
using Result = expected<T, Error>;

// The exception API for every function: throws std::system_error(code, message).
template <class T>
T orThrow(Result<T> r)
{
    if (!r) {
        const Error& e = r.error();
        if (e.message == e.code.message())
            throw std::system_error(e.code); // what() would repeat the same text twice
        throw std::system_error(e.code, e.message);
    }
    if constexpr (!std::is_void_v<T>)
        return std::move(*r);
}

// What encodeBytes() reads: a std::string, std::string_view or literal (without the NUL at its end), a std::vector, std::array
// or span of std::uint8_t. Does not own the bytes: like a std::string_view, it is for parameters.
class Input : public span<const std::uint8_t> {
    using Span = span<const std::uint8_t>;

public:
    Input() = default;

    template <class T, std::enable_if_t<std::is_convertible_v<const T&, Span>, int> = 0>
    Input(const T& data) : Span(data)
    {
    }

    // Classes only. Not a char*: in f(p, n) the size n would be taken for the next parameter. Say
    // std::string_view(p, n).
    template <class T, std::enable_if_t<std::is_class_v<T> && !std::is_convertible_v<const T&, Span> &&
                                            std::is_convertible_v<const T&, std::string_view>, int> = 0>
    Input(const T& text)
        : Span(reinterpret_cast<const std::uint8_t*>(std::string_view(text).data()), std::string_view(text).size())
    {
    }

    // A literal or a constant array: all of it, but for one NUL at its end. A NUL inside is data.
    template <std::size_t N>
    Input(const char (&text)[N]) : Input(std::string_view(text, text[N - 1] == '\0' ? N - 1 : N))
    {
    }

    // A buffer, not text: say how much of it is data, std::string_view(buf, n).
    template <std::size_t N>
    Input(char (&)[N]) = delete;

    // {pointer, size} and {first, last}, as for a span.
    template <class It, std::enable_if_t<std::is_constructible_v<Span, It, std::size_t>, int> = 0>
    Input(It first, std::size_t size) : Span(first, size)
    {
    }
    template <class It, class End,
              std::enable_if_t<!std::is_integral_v<End> && std::is_constructible_v<Span, It, End>, int> = 0>
    Input(It first, End last) : Span(first, last)
    {
    }
};

class Code;

namespace detail {

Result<Code> encodeAs(Symbology symbology, const unsigned char* data, std::size_t size, int mode, const Options& options);

struct Delete {
    void operator()(zint_symbol* s) const noexcept { ZBarcode_Delete(s); }
};
using Symbol = std::unique_ptr<zint_symbol, Delete>;

inline Error error(errc e, std::string message) { return Error{make_error_code(e), std::move(message)}; }
inline unexpected<Error> fail(errc e, std::string message)
{
    return unexpected<Error>(error(e, std::move(message)));
}
inline unexpected<Error> badOption(std::string message) { return fail(errc::invalid_option, std::move(message)); }

inline bool isOneOf(int symbology, std::initializer_list<int> list) noexcept
{
    for (const int s : list)
        if (s == symbology)
            return true;
    return false;
}

inline bool has(const zint_symbol& s, unsigned capability) noexcept
{
    return ZBarcode_Cap(s.symbology, capability) != 0;
}

inline float rowHeight(const zint_symbol& s, int y) noexcept
{
    if (s.row_height[y] != 0)
        return s.row_height[y];
    float fixed = 0; // the rows without a height share what the others leave
    int others = 0;
    for (int i = 0; i < s.rows; ++i) {
        fixed += s.row_height[i];
        others += s.row_height[i] == 0;
    }
    return (s.height - fixed) / static_cast<float>(others);
}

// set() writes the options into the C symbol and gives the reason when it cannot. C ignores most wrong values
// without a word, so they are all checked here.
inline constexpr const char* otherKind = "these options are for another symbology";
inline constexpr bool in(int value, int first, int last) noexcept { return value >= first && value <= last; }

inline const char* set(zint_symbol&, std::monostate) noexcept { return nullptr; }

inline const char* set(zint_symbol& s, const QrOptions& o) noexcept
{
    if (!isOneOf(s.symbology, {BARCODE_QRCODE, BARCODE_HIBC_QR}))
        return otherKind;
    if (o.level != QrOptions::Level::Auto && !in(static_cast<int>(o.level), 1, 4))
        return "unknown QR Code error correction level";
    if (!in(o.version, 0, 40))
        return "the QR Code version is not in 1..40";
    if (!in(o.mask, -1, 7))
        return "the QR Code mask is not in 0..7";
    s.option_1 = static_cast<int>(o.level);
    s.option_2 = o.version;
    s.option_3 = (o.mask + 1) * 256;
    return nullptr;
}

inline const char* set(zint_symbol& s, const MicroQrOptions& o) noexcept
{
    if (s.symbology != BARCODE_MICROQR)
        return otherKind;
    if (o.level != MicroQrOptions::Level::Auto && !in(static_cast<int>(o.level), 1, 3))
        return "unknown Micro QR Code error correction level";
    if (!in(o.version, 0, 4))
        return "the Micro QR Code version is not in 1..4";
    s.option_1 = static_cast<int>(o.level);
    s.option_2 = o.version;
    return nullptr;
}

inline const char* set(zint_symbol& s, const RectangularMicroQrOptions& o) noexcept
{
    using Level = RectangularMicroQrOptions::Level;
    if (s.symbology != BARCODE_RMQR)
        return otherKind;
    if (o.level != Level::Auto && o.level != Level::M && o.level != Level::H)
        return "unknown rMQR error correction level";
    if (!in(o.version, 0, 32))
        return "the rMQR version is not in 1..32";
    s.option_1 = static_cast<int>(o.level);
    s.option_2 = o.version;
    return nullptr;
}

inline const char* set(zint_symbol& s, const DataMatrixOptions& o) noexcept
{
    using Shape = DataMatrixOptions::Shape;
    if (!isOneOf(s.symbology, {BARCODE_DATAMATRIX, BARCODE_HIBC_DM}))
        return otherKind;
    if (o.shape != Shape::Any && o.shape != Shape::Square && o.shape != Shape::AnyWithExtensions)
        return "unknown Data Matrix shape";
    if (!in(o.size, 0, 48))
        return "the Data Matrix size is not in 1..48";
    if (o.size != 0 && o.shape != Shape::Any)
        return "give the Data Matrix shape or its size, not both";
    s.option_2 = o.size;
    s.option_3 = o.shape == Shape::Square ? DM_SQUARE : o.shape == Shape::AnyWithExtensions ? DM_DMRE : 0;
    return nullptr;
}

inline const char* set(zint_symbol& s, const AztecOptions& o) noexcept
{
    if (!isOneOf(s.symbology, {BARCODE_AZTEC, BARCODE_HIBC_AZTEC}))
        return otherKind;
    const bool automatic = o.correction == AztecOptions::Correction::Auto;
    if (!automatic && !in(static_cast<int>(o.correction), 1, 4))
        return "unknown Aztec Code error correction";
    if (!in(o.size, 0, 36))
        return "the Aztec Code size is not in 1..36";
    if (o.size != 0 && !automatic)
        return "give the Aztec Code error correction or its size, not both";
    s.option_1 = static_cast<int>(o.correction);
    s.option_2 = o.size;
    return nullptr;
}

inline const char* set(zint_symbol& s, const Pdf417Options& o) noexcept
{
    if (!isOneOf(s.symbology, {BARCODE_PDF417, BARCODE_PDF417COMP, BARCODE_HIBC_PDF}))
        return otherKind;
    if (!in(o.correction, -1, 8))
        return "the PDF417 error correction is not in 0..8";
    if (!in(o.columns, 0, 30))
        return "the number of PDF417 columns is not in 1..30";
    if (o.rows != 0 && !in(o.rows, 3, 90))
        return "the number of PDF417 rows is not in 3..90";
    s.option_1 = o.correction;
    s.option_2 = o.columns;
    s.option_3 = o.rows;
    return nullptr;
}

inline const char* set(zint_symbol& s, const MicroPdf417Options& o) noexcept
{
    if (!isOneOf(s.symbology, {BARCODE_MICROPDF417, BARCODE_HIBC_MICPDF}))
        return otherKind;
    if (!in(o.columns, 0, 4))
        return "the number of MicroPDF417 columns is not in 1..4";
    s.option_2 = o.columns;
    return nullptr;
}

inline const char* set(zint_symbol& s, const CodablockOptions& o) noexcept
{
    if (!isOneOf(s.symbology, {BARCODE_CODABLOCKF, BARCODE_HIBC_BLOCKF}))
        return otherKind;
    if (o.rows != 0 && !in(o.rows, 2, 44)) // C makes a Code 128 for 1
        return "the number of Codablock-F rows is not in 2..44";
    if (o.columns != 0 && !in(o.columns, 9, 67))
        return "the number of Codablock-F columns is not in 9..67";
    if (o.rows != 0)
        s.option_1 = o.rows;
    s.option_2 = o.columns;
    return nullptr;
}

inline const char* set(zint_symbol& s, const MinRowsOptions& o) noexcept
{
    if (!isOneOf(s.symbology, {BARCODE_CODE16K, BARCODE_CODE49}))
        return otherKind;
    if (o.minRows != 0 && !in(o.minRows, 2, s.symbology == BARCODE_CODE16K ? 16 : 8))
        return "the number of rows is not in 2..16 for Code 16K, 2..8 for Code 49";
    if (o.minRows != 0)
        s.option_1 = o.minRows;
    return nullptr;
}

inline const char* set(zint_symbol& s, const DataBarStackedOptions& o) noexcept
{
    if (s.symbology != BARCODE_DBAR_EXPSTK)
        return otherKind;
    if (!in(o.columns, 0, 11))
        return "the number of DataBar columns is not in 1..11";
    if (o.maxRows != 0 && !in(o.maxRows, 2, 11))
        return "the number of DataBar rows is not in 2..11";
    if (o.columns != 0 && o.maxRows != 0)
        return "give the number of DataBar columns or rows, not both";
    s.option_2 = o.columns;
    s.option_3 = o.maxRows;
    return nullptr;
}

inline const char* set(zint_symbol& s, const CheckDigitOptions& o) noexcept
{
    using Check = CheckDigitOptions::Check;
    const bool always = isOneOf(s.symbology, {BARCODE_CODE93, BARCODE_PLESSEY});
    if (!always &&
        !isOneOf(s.symbology, {BARCODE_CODE39, BARCODE_EXCODE39, BARCODE_LOGMARS, BARCODE_CODABAR, BARCODE_C25STANDARD,
                               BARCODE_C25INTER, BARCODE_C25IATA, BARCODE_C25LOGIC, BARCODE_C25IND}))
        return otherKind;
    // The values of option_2. Codabar has them the other way round.
    const int shown = s.symbology == BARCODE_CODABAR ? 2 : 1;
    switch (o.check) {
    case Check::Auto: return nullptr;
    case Check::Off: return always ? "this symbology always has check digits" : nullptr;
    case Check::Hidden: s.option_2 = always ? 0 : 3 - shown; return nullptr;
    case Check::Shown: s.option_2 = shown; return nullptr;
    }
    return "unknown kind of check digit";
}

inline const char* set(zint_symbol& s, const Code11Options& o) noexcept
{
    if (s.symbology != BARCODE_CODE11)
        return otherKind;
    if (!in(o.checkDigits, 0, 2))
        return "the number of Code 11 check digits is not in 0..2";
    s.option_2 = o.checkDigits == 0 ? 2 : o.checkDigits == 1 ? 1 : 0;
    return nullptr;
}

inline const char* set(zint_symbol& s, const MsiPlesseyOptions& o) noexcept
{
    if (s.symbology != BARCODE_MSI_PLESSEY)
        return otherKind;
    if (!in(static_cast<int>(o.check), 0, 6))
        return "unknown MSI Plessey check digits";
    s.option_2 = static_cast<int>(o.check) + (o.check != MsiPlesseyOptions::Check::Off && !o.shown ? 10 : 0);
    return nullptr;
}

// Into the 128 bytes of C, with a NUL at the end.
inline const char* setPrimary(zint_symbol& s, const std::string& text) noexcept
{
    if (text.size() >= sizeof(s.primary))
        return "the data of the linear code is over 127 bytes";
    if (text.find('\0') != std::string::npos)
        return "a NUL in the data of the linear code or in the postcode";
    std::memcpy(s.primary, text.c_str(), text.size() + 1);
    return nullptr;
}

inline const char* set(zint_symbol& s, const CompositeOptions& o) noexcept
{
    if (!has(s, ZINT_CAP_COMPOSITE))
        return otherKind;
    if (!in(static_cast<int>(o.type), 0, 3))
        return "unknown type of composite symbol";
    if (o.type != CompositeOptions::Type::Auto)
        s.option_1 = static_cast<int>(o.type);
    return setPrimary(s, o.linear);
}

inline const char* set(zint_symbol& s, const MaxiCodeOptions& o)
{
    if (s.symbology != BARCODE_MAXICODE)
        return otherKind;
    if (o.postcode.empty()) {
        if (o.country != 0 || o.service != 0)
            return "a MaxiCode with a country or a service needs a postcode";
        s.option_1 = o.moreCorrection ? 5 : 4;
        return nullptr;
    }
    if (o.moreCorrection)
        return "a MaxiCode with a postcode has no other error correction";
    if (!in(o.country, 0, 999) || !in(o.service, 0, 999))
        return "the MaxiCode country or service is not in 0..999";
    // C cuts a postcode after 6 letters, or at the first space between digits.
    const bool digits = o.postcode.find_first_not_of("0123456789") == std::string::npos;
    if (o.postcode.size() > (digits ? 9u : 6u))
        return "the MaxiCode postcode is over 9 digits or 6 other characters";
    char numbers[8];
    std::snprintf(numbers, sizeof(numbers), "%03d%03d", o.country, o.service);
    s.option_1 = digits ? 2 : 3;
    return setPrimary(s, o.postcode + numbers);
}

// One symbol in C, at the point where ZBarcode_Encode has run.
struct Encoded {
    Symbol symbol;
    int result;
};

inline Encoded run(const zint_symbol& settings, const unsigned char* data, std::size_t size, int eci)
{
    Encoded e{Symbol(ZBarcode_Create()), ZINT_ERROR_MEMORY};
    if (!e.symbol)
        return e;
    zint_symbol& s = *e.symbol;
    s.symbology = settings.symbology;
    s.height = settings.height;
    s.input_mode = settings.input_mode;
    s.option_1 = settings.option_1;
    s.option_2 = settings.option_2;
    s.option_3 = settings.option_3;
    std::memcpy(s.primary, settings.primary, sizeof(s.primary));
    s.eci = eci;
    // C reads up to a NUL when the size is 0. One byte over its limit is enough for its error, and fits in an int.
    const auto length = static_cast<int>(size <= ZINT_MAX_DATA_LEN ? size : ZINT_MAX_DATA_LEN + 1);
    e.result = ZBarcode_Encode(&s, size == 0 ? reinterpret_cast<const unsigned char*>("") : data, length);
    return e;
}

inline Error errorOf(const zint_symbol* s, int result)
{
    const errc e = result == ZINT_WARN_INVALID_OPTION ? errc::invalid_option : static_cast<errc>(result);
    std::string message = s ? s->errtxt : "";
    if (result == ZINT_WARN_INVALID_OPTION && message.compare(0, 7, "Warning") == 0)
        message.replace(0, 7, "Error"); // here it is one
    return error(e, message.empty() ? make_error_code(e).message() : std::move(message));
}

} // namespace detail

// An encoded barcode: its modules, and functions that draw it. A value: copies are cheap (they share one symbol, which
// never changes) and may be used from many threads. There is no empty Code: moving from one copies it.
class Code {
public:
    Code(const Code&) = default;
    Code& operator=(const Code&) = default;

    Symbology symbology() const noexcept { return static_cast<Symbology>(symbol_->symbology); }

    // The modules, without the quiet zone and the text.
    int width() const noexcept { return symbol_->width; }
    int rows() const noexcept { return symbol_->rows; }

    // Whether the module is dark. Ultracode: whether it is not white; svg() and bitmap() give its colours.
    // MaxiCode: hexagons, with every second row half a module to the right and the bull's eye not among them.
    bool at(int x, int y) const noexcept
    {
        assert(x >= 0 && y >= 0 && x < width() && y < rows());
        const unsigned char* row = symbol_->encoded_data[y];
        if (symbol_->symbology == BARCODE_ULTRA)
            return row[x] != 0 && row[x] != 8;
        return (row[x >> 3] >> (x & 7)) & 1;
    }

    // The height of a row in modules: 1 in a matrix code, much more in a linear one.
    float rowHeight(int y) const noexcept
    {
        assert(y >= 0 && y < rows());
        return detail::rowHeight(*symbol_, y);
    }

    // The human readable text in UTF-8, as printed under the code; empty for the symbologies without one.
    std::string_view text() const noexcept
    {
        return {reinterpret_cast<const char*>(symbol_->text), static_cast<std::size_t>(symbol_->text_length)};
    }

    // What C has changed or found wrong although it made the code: errc::uses_eci, noncompliant, text_truncated.
    // C gives one warning at a time. Only behind uses_eci the wrapper looks for another: a wrong check digit in GS1 data
    // can stay hidden behind the warning about an ECI in GS1 data, or about an EAN-8 with an add-on.
    const std::vector<Error>& warnings() const noexcept { return *warnings_; }

    // The SVG file. Errors: invalid_option (a wrong style), memory.
    Result<std::string> svg(const Style& style = {}) const { return file("x.svg", style, 0.1f); }

    // Red, green and blue, 3 bytes for a pixel. Errors: invalid_option (a wrong style; the text needs a scale of 1 or
    // more), noncompliant (a MaxiCode too small to keep its shape), memory (over 1 GB).
    Result<Bitmap> bitmap(const Style& style = {}) const
    {
        auto s = styled(style, minBitmapScale());
        if (!s)
            return unexpected<Error>(s.error());
        if (auto e = notForBitmap(**s, style, false))
            return unexpected<Error>(std::move(*e));
        const int result = ZBarcode_Buffer(s->get(), static_cast<int>(style.rotation));
        if (result != 0)
            return unexpected<Error>(detail::errorOf(s->get(), result));
        Bitmap b;
        b.width = (*s)->bitmap_width;
        b.height = (*s)->bitmap_height;
        const auto size = static_cast<std::size_t>(b.width) * static_cast<std::size_t>(b.height) * 3;
        b.pixels.assign((*s)->bitmap, (*s)->bitmap + size);
        return b;
    }

    // The same in shades of grey, a byte for a pixel: 0 black .. 255 white.
    Result<Bitmap> greyBitmap(const Style& style = {}) const
    {
        auto b = bitmap(style);
        if (b) {
            auto& p = b->pixels;
            for (std::size_t i = 0; i < p.size() / 3; ++i) // the usual weights of the eye
                p[i] = static_cast<std::uint8_t>((p[3 * i] * 299 + p[3 * i + 1] * 587 + p[3 * i + 2] * 114) / 1000);
            p.resize(p.size() / 3);
            p.shrink_to_fit();
        }
        return b;
    }

    // Writes the file, over an old one. The name says the format: .svg, .gif or .bmp.
    // Errors: as svg() and bitmap(), invalid_option (another name, a GIF over 65535 pixels wide or high), file_access,
    // file_write (the file may then be incomplete).
    Result<void> save(const std::filesystem::path& name, const Style& style = {}) const
    {
        if (name.native().find(std::filesystem::path::value_type(0)) != std::filesystem::path::string_type::npos)
            return detail::badOption("the name of the file has a NUL"); // the system would cut it there
        const auto extension = name.extension();
        const bool isSvg = extension == ".svg" || extension == ".SVG";
        const bool isGif = extension == ".gif" || extension == ".GIF";
        if (!isSvg && !isGif && extension != ".bmp" && extension != ".BMP")
            return detail::badOption("the name of the file does not end with .svg, .gif or .bmp");
        const auto content = isSvg ? svg(style) : file(isGif ? "x.gif" : "x.bmp", style, minBitmapScale());
        if (!content)
            return unexpected<Error>(content.error());
        std::ofstream out(name, std::ios::binary);
        if (!out)
            return detail::fail(errc::file_access, make_error_code(errc::file_access).message());
        out.write(content->data(), static_cast<std::streamsize>(content->size()));
        out.close();
        if (!out)
            return detail::fail(errc::file_write, make_error_code(errc::file_write).message());
        return {};
    }

private:
    friend Result<Code> detail::encodeAs(Symbology, const unsigned char*, std::size_t, int, const Options&);
    Code(detail::Symbol symbol, std::vector<Error> warnings)
        : symbol_(std::move(symbol)), warnings_(std::make_shared<const std::vector<Error>>(std::move(warnings)))
    {
    }

    // C makes a smaller scale bigger without a word.
    float minBitmapScale() const noexcept
    {
        return symbol_->symbology == BARCODE_MAXICODE ? 0.2f : symbol_->symbology == BARCODE_DOTCODE ? 1.0f : 0.5f;
    }

    // What C would leave out of a bitmap without a word, or write past the end of it.
    std::optional<Error> notForBitmap(const zint_symbol& s, const Style& style, bool transparent) const
    {
        const auto bad = [](const char* why) { return detail::error(errc::invalid_option, why); };
        if (!style.background && !transparent)
            return bad("a bitmap has no transparent background");
        if (s.show_hrt && s.text_length != 0 && style.scale < 1)
            return bad("the text needs a scale of 1 or more in a bitmap; or set Style::text to false");
        // Without its text C counts too few lines for an EAN or UPC with an add-on (raster.c, addon_row_adj_si).
        if (detail::has(s, ZINT_CAP_EANUPC) && text().find('+') != std::string_view::npos && rowHeight(rows() - 1) < 4)
            return bad("an EAN or UPC with an add-on must be at least 4 modules high in a bitmap");
        // C has a limit of 1 GB, but in a 32-bit program its size_t wraps before that. So here the size is estimated:
        // never too low (13 and 7 are more than any quiet zone, 20 more than the text), up to a few times too high.
        if constexpr (sizeof(std::size_t) < 8) {
            const double module = (s.symbology == BARCODE_MAXICODE ? 10.0 : 2.0) * style.scale + 1;
            const double across = s.width + 2.0 * (s.whitespace_width + s.border_width + 13);
            const double down = s.height + 2.0 * (s.whitespace_height + s.border_width + 7) + 20;
            if (across * module * down * module > 4e9)
                return detail::error(errc::memory, "the bitmap is too big for a 32-bit program");
        }
        return std::nullopt;
    }

    // A copy of the symbol with the style in it, for C to draw: drawing changes the symbol.
    Result<detail::Symbol> styled(const Style& style, float minScale) const
    {
        // Written so that a NaN fails too. C checks these numbers only while encoding.
        if (!(style.scale >= minScale && style.scale <= 200))
            return detail::badOption("the scale is not in " + std::to_string(minScale).substr(0, 3) + "..200");
        if (!detail::in(style.marginX, 0, 100) || !detail::in(style.marginY, 0, 100))
            return detail::badOption("a margin is not in 0..100");
        detail::Symbol copy(ZBarcode_Create());
        if (!copy)
            return unexpected<Error>(detail::errorOf(nullptr, ZINT_ERROR_MEMORY));
        zint_symbol& s = *copy;
        s = *symbol_; // owns nothing but itself: no output was made from it
        s.fgcolor = s.fgcolour;
        s.bgcolor = s.bgcolour;

        s.scale = style.scale;
        s.whitespace_width = style.marginX;
        s.whitespace_height = style.marginY;
        s.show_hrt = style.text;
        s.output_options |= style.quietZone ? BARCODE_QUIET_ZONES : BARCODE_NO_QUIET_ZONES;
        if (style.embedFont)
            s.output_options |= EMBED_VECTOR_FONT;
        if (style.border != Border::Standard) {
            // Not BARCODE_BIND: only the stacked symbologies have it now, for the lines between their rows.
            s.output_options &= ~(BARCODE_BOX | BARCODE_BIND_TOP);
            s.border_width = style.border == Border::Off ? 0 : style.borderWidth;
            switch (style.border) {
            case Border::Box: s.output_options |= BARCODE_BOX; break;
            case Border::Bars: s.output_options |= BARCODE_BIND; break;
            case Border::TopBar: s.output_options |= BARCODE_BIND_TOP; break;
            case Border::Off: break;
            default: return detail::badOption("unknown kind of border");
            }
            if (style.border != Border::Off && !detail::in(style.borderWidth, 1, 100))
                return detail::badOption("the width of the border is not in 1..100");
        }
        const Colour f = style.foreground, b = style.background.value_or(Colour{255, 255, 255});
        std::snprintf(s.fgcolour, sizeof(s.fgcolour), "%02X%02X%02X", f.red, f.green, f.blue);
        std::snprintf(s.bgcolour, sizeof(s.bgcolour), "%02X%02X%02X%s", b.red, b.green, b.blue,
                      style.background ? "" : "00");
        return copy;
    }

    // The content of a file of the kind that the name says, made in memory.
    Result<std::string> file(const char* name, const Style& style, float minScale) const
    {
        auto s = styled(style, minScale);
        if (!s)
            return unexpected<Error>(s.error());
        const bool isGif = std::strcmp(name, "x.gif") == 0;
        if (std::strcmp(name, "x.svg") != 0)
            if (auto e = notForBitmap(**s, style, isGif))
                return unexpected<Error>(std::move(*e));
        std::memcpy((*s)->outfile, name, std::strlen(name) + 1);
        (*s)->output_options |= BARCODE_MEMORY_FILE;
        const int result = ZBarcode_Print(s->get(), static_cast<int>(style.rotation));
        if (result != 0)
            return unexpected<Error>(detail::errorOf(s->get(), result));
        // The format has 16 bits for each, and C writes the lowest ones of a bigger number.
        if (isGif && ((*s)->bitmap_width > 65535 || (*s)->bitmap_height > 65535))
            return detail::badOption("a GIF cannot be over 65535 pixels wide or high");
        return std::string(reinterpret_cast<const char*>((*s)->memfile), static_cast<std::size_t>((*s)->memfile_size));
    }

    std::shared_ptr<const zint_symbol> symbol_;
    std::shared_ptr<const std::vector<Error>> warnings_;
};

namespace detail {

// For the functions below. mode: DATA_MODE, UNICODE_MODE or GS1_MODE.
inline Result<Code> encodeAs(Symbology symbology, const unsigned char* data, std::size_t size, int mode,
                             const Options& options)
{
    if (!ZBarcode_ValidID(static_cast<int>(symbology)))
        return badOption("unknown symbology"); // C makes a Code 128
    if (std::isnan(options.height))
        return badOption("the height is not a number"); // C lets it through
    zint_symbol settings{};
    settings.symbology = static_cast<int>(symbology);
    settings.option_1 = -1;
    settings.height = options.height;
    settings.input_mode = mode;
    // C drops a BOM in front of UTF-8 text, but only after it has looked at the length.
    const bool bom = mode == UNICODE_MODE && size > 3 && std::memcmp(data, "\xEF\xBB\xBF", 3) == 0;
    const std::size_t length = bom ? size - 3 : size;
    if (length != 0 && data[size - length] == '(') // GS1 data starts with an application identifier, in these or in [ ]
        settings.input_mode |= GS1PARENS_MODE;
    if (const char* why = std::visit([&](const auto& o) { return set(settings, o); }, options.specific))
        return badOption(why);
    if (options.height != 0 && has(settings, ZINT_CAP_FIXED_RATIO))
        return badOption("a matrix code has no other height: use Style::scale");
    if (symbology == Symbology::Gs1_128 && length == sizeof(settings.text)) // C lets it in, with a NUL after its text[256]
        return fail(errc::too_long, "the data of a GS1-128 is over 255 bytes");
    // No more than this fits. To find that out C takes up to 0.9 MB of stack, and a thread on Windows has 1 MB.
    if (symbology == Symbology::CodablockF && length > 5452)
        return fail(errc::too_long, "the data of a Codablock-F is over 5452 bytes");

    auto encoded = run(settings, data, size, options.eci);
    const int result = encoded.result;
    if (result == ZINT_WARN_INVALID_OPTION || result >= ZINT_ERROR)
        return unexpected<Error>(errorOf(encoded.symbol.get(), result));

    std::vector<Error> warnings;
    if (result != 0)
        warnings.push_back(errorOf(encoded.symbol.get(), result));
    if (result == ZINT_WARN_USES_ECI) {
        // This warning takes the place of any other. With the ECI given C has no reason for it and tells the next one.
        const auto again = run(settings, data, size, encoded.symbol->eci);
        if (again.result == ZINT_WARN_INVALID_OPTION || again.result >= ZINT_ERROR)
            return unexpected<Error>(errorOf(again.symbol.get(), again.result));
        if (again.result != 0)
            warnings.push_back(errorOf(again.symbol.get(), again.result));
    }
    // C warns that it took another type of composite symbol, but a warning about the linear part hides that.
    if (const auto* c = std::get_if<CompositeOptions>(&options.specific))
        if (c->type != CompositeOptions::Type::Auto && encoded.symbol->option_1 != static_cast<int>(c->type))
            return badOption("the data does not fit in the type of composite symbol asked for");
    // With the rows given too, C takes more columns without a word.
    if (const auto* c = std::get_if<CodablockOptions>(&options.specific))
        if (c->columns != 0 && encoded.symbol->option_2 != c->columns)
            return badOption("the data does not fit in the rows and columns asked for");
    zint_symbol& s = *encoded.symbol;
    if (s.width > static_cast<int>(sizeof(s.encoded_data[0]) * 8)) // the longest Gs1_128Cc: C writes into the next row
        return fail(errc::too_long, "the symbol is over 1152 modules wide");
    // The 2D part takes its height from the linear one, down to half a module.
    if (options.height == 0 && has(s, ZINT_CAP_COMPOSITE) && rowHeight(s, s.rows - 1) < 5)
        warnings.push_back(error(errc::noncompliant, "the 2D part leaves too little height for the linear code: set Options::height"));
    if (options.height != 0 && std::fabs(encoded.symbol->height - options.height) > options.height * 0.001f)
        return badOption("the height is too small for this symbology");
    return Code(std::move(encoded.symbol), std::move(warnings));
}

} // namespace detail

// Encodes text in UTF-8. Characters that the symbology does not have are an error (invalid_data); the 2D ones with ECI
// have them all, but some readers do not know ECI (see Code::warnings). A BOM at the start is dropped.
// Many linear symbologies complete the data: a check digit, zeros in front of a short EAN, upper case. Code::text() shows
// it, but the postal ones have no text.
// Errors: too_long (over a limit of the symbology, or too short), invalid_data, invalid_check (the given check digit is
// wrong), invalid_option, memory.
inline Result<Code> encode(Symbology symbology, std::string_view text, const Options& options = {})
{
    return detail::encodeAs(symbology, reinterpret_cast<const unsigned char*>(text.data()), text.size(), UNICODE_MODE, options);
}

// Encodes bytes as they are. A reader takes them for Latin-1, or for the character set in Options::eci.
inline Result<Code> encodeBytes(Symbology symbology, Input bytes, const Options& options = {})
{
    return detail::encodeAs(symbology, bytes.data(), bytes.size(), DATA_MODE, options);
}

// Encodes GS1 data, like "[01]09501101530003[10]ABC" or the same with ( ): a GS1 DataMatrix, GS1 QR Code and so on.
// Symbologies that are always GS1 (Gs1_128, DataBarExpanded, the Cc ones) do the same in encode().
// Errors: as encode(); invalid_data (a wrong application identifier or length), invalid_option (not for this symbology).
inline Result<Code> encodeGs1(Symbology symbology, std::string_view text, const Options& options = {})
{
    return detail::encodeAs(symbology, reinterpret_cast<const unsigned char*>(text.data()), text.size(), GS1_MODE, options);
}

}} // namespace zint::cxx23 or zint::cxx17
