#undef NDEBUG // keep asserts in Release builds
#define None 0L // as <X11/X.h> does: the header must compile after it
#include <zint.hpp>

#include <algorithm>
#include <cassert>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
#ifdef _MSC_VER
#include <crtdbg.h>
#include <cstdlib>
#endif

// The wrapper must do what the C API does with the same input: the same modules, texts, bitmaps and files, and the
// same ZINT_* code and errtxt. Raw below is that C API, used as a C program would.
// Deliberate differences (fixes), each one tested here:
//  1. ZINT_WARN_INVALID_OPTION is an error, with the code ZINT_ERROR_INVALID_OPTION: C draws something else than asked.
//  2. Options out of range and options of another symbology are an error; C mostly ignores them without a word.
//  3. C gives one warning; the one about an ECI hides the others. The wrapper gives both, or the error of point 1.
//  4. An unknown symbology is an error; C makes a Code 128, with a warning at most.
//  5. NaN as the height or the scale is an error; C lets it through its checks.
//  6. A height that cannot be had (matrix codes, too few modules for the rows) is an error; C takes another one.
//  7. GS1-128 data of 256 bytes is an error, as a longer one is in C, which writes a byte past its text[256]. The test
//     never makes that C call.
//  8. A bitmap of an EAN/UPC with an add-on, under 4 modules high, is an error; without its text C writes past the end
//     of the bitmap. The test never makes that C call.
//  9. A scale that C would raise, and one at which it drops the text from a bitmap, are errors.
// 10. A MaxiCode postcode that C would cut is an error, and so is the data of a linear part over 127 bytes.
// 11. A GIF over 65535 pixels wide or high is an error; C writes the size modulo 65536.
// 12. save() does not make missing directories; C does.
// 13. A composite symbol whose 2D part leaves the linear one less than 5 modules gets a warning.
// 14. A symbol over 1152 modules wide (only the longest Gs1_128Cc) is an error; C writes into the next row.
// 15. Codablock-F data over 5452 bytes is an error at once, as it is in C, which takes 0.9 MB of stack for that.

using namespace zint;

static_assert(int(errc::text_truncated) == ZINT_WARN_HRT_TRUNCATED && int(errc::uses_eci) == ZINT_WARN_USES_ECI &&
              int(errc::noncompliant) == ZINT_WARN_NONCOMPLIANT && int(errc::too_long) == ZINT_ERROR_TOO_LONG &&
              int(errc::invalid_data) == ZINT_ERROR_INVALID_DATA && int(errc::invalid_check) == ZINT_ERROR_INVALID_CHECK &&
              int(errc::invalid_option) == ZINT_ERROR_INVALID_OPTION && int(errc::memory) == ZINT_ERROR_MEMORY &&
              int(errc::encoding_problem) == ZINT_ERROR_ENCODING_PROBLEM &&
              int(errc::file_access) == ZINT_ERROR_FILE_ACCESS && int(errc::file_write) == ZINT_ERROR_FILE_WRITE);
static_assert(std::is_copy_constructible_v<Code> && !std::is_default_constructible_v<Code>);

struct Sample {
    Symbology symbology;
    const char* text;
    const char* linear; // of a composite one
};

// Every symbology of the enum, with data that it takes.
static const Sample samples[] = {
    {Symbology::Code11, "123-45", ""},
    {Symbology::C25Standard, "9212320967", ""},
    {Symbology::C25Interleaved, "9212320967", ""},
    {Symbology::C25Iata, "9212320967", ""},
    {Symbology::C25DataLogic, "9212320967", ""},
    {Symbology::C25Industrial, "9212320967", ""},
    {Symbology::Code39, "1A", ""},
    {Symbology::Code39Extended, "123.45#@fd", ""},
    {Symbology::Ean8, "1234567", ""},
    {Symbology::Ean2AddOn, "12", ""},
    {Symbology::Ean5AddOn, "54321", ""},
    {Symbology::Ean13, "331234567890+12", ""},
    {Symbology::Gs1_128, "[01]98898765432106[3202]012345[15]991231", ""},
    {Symbology::Codabar, "A37859B", ""},
    {Symbology::Code128, "130170X178", ""},
    {Symbology::DeutschePostLeitcode, "5082310010", ""},
    {Symbology::DeutschePostIdentcode, "800056001", ""},
    {Symbology::Code16K, "ab0123456789", ""},
    {Symbology::Code49, "MULTIPLE ROWS IN CODE 49", ""},
    {Symbology::Code93, "C93", ""},
    {Symbology::Flattermarken, "1304056", ""},
    {Symbology::DataBarOmni, "0950110153001", ""},
    {Symbology::DataBarLimited, "0950110153001", ""},
    {Symbology::DataBarExpanded, "[01]98898765432106[3202]012345[15]991231", ""},
    {Symbology::Telepen, "Z80", ""},
    {Symbology::UpcA, "72527270270+12345", ""},
    {Symbology::UpcAWithCheck, "725272702703", ""},
    {Symbology::UpcE, "123456+12", ""},
    {Symbology::UpcEWithCheck, "01234565", ""},
    {Symbology::Postnet, "12345678901", ""},
    {Symbology::MsiPlessey, "6502", ""},
    {Symbology::Fim, "C", ""},
    {Symbology::Logmars, "12345/ABCDE", ""},
    {Symbology::Pharmacode, "130170", ""},
    {Symbology::Pzn, "2758089", ""},
    {Symbology::PharmacodeTwoTrack, "29876543", ""},
    {Symbology::CepNet, "12345678", ""},
    {Symbology::Pdf417, "Ala ma kota 1234567890", ""},
    {Symbology::Pdf417Compact, "Ala ma kota 1234567890", ""},
    {Symbology::MaxiCode, "1Z00004951 GUPSN", ""},
    {Symbology::QrCode, "https://example.com/?a=1&b=2", ""},
    {Symbology::Code128WithoutC, "130170X178", ""},
    {Symbology::AustraliaPost, "96184209", ""},
    {Symbology::AustraliaPostReplyPaid, "12345678", ""},
    {Symbology::AustraliaPostRouting, "34554201", ""},
    {Symbology::AustraliaPostRedirection, "98722999", ""},
    {Symbology::Isbn, "9789295055124", ""},
    {Symbology::Rm4scc, "W1J0TR01", ""},
    {Symbology::DataMatrix, "Ala ma kota 1234567890", ""},
    {Symbology::Ean14, "9889876543210", ""},
    {Symbology::Vin, "2FTPX28L0XCA15511", ""},
    {Symbology::CodablockF, "CODABLOCK F Symbology", ""},
    {Symbology::Nve18, "37612345000001003", ""},
    {Symbology::JapanPost, "15400233-16-4-205", ""},
    {Symbology::KoreaPost, "923457", ""},
    {Symbology::DataBarStacked, "9889876543210", ""},
    {Symbology::DataBarStackedOmni, "9889876543210", ""},
    {Symbology::DataBarExpandedStacked, "[01]98898765432106[3202]012345[15]991231", ""},
    {Symbology::Planet, "4012345235636", ""},
    {Symbology::MicroPdf417, "12345678", ""},
    {Symbology::UspsIntelligentMail, "01234567094987654321-01234", ""},
    {Symbology::Plessey, "C64", ""},
    {Symbology::TelepenNumeric, "466X33", ""},
    {Symbology::Itf14, "9212320967145", ""},
    {Symbology::Kix, "2500GG30250", ""},
    {Symbology::Aztec, "Ala ma kota 1234567890", ""},
    {Symbology::Daft, "AAFDTTDAFADTFTTFFFDATFTADTTFFTDAFAFDTF", ""},
    {Symbology::Dpd, "000393206219912345678101040", ""},
    {Symbology::MicroQr, "01234567", ""},
    {Symbology::HibcCode128, "A999BJC5D6E71", ""},
    {Symbology::HibcCode39, "14352312", ""},
    {Symbology::HibcDataMatrix, "/ACMRN123456/V200912190833", ""},
    {Symbology::HibcQrCode, "/ACMRN123456/V200912190833", ""},
    {Symbology::HibcPdf417, "/ACMRN123456/V200912190833", ""},
    {Symbology::HibcMicroPdf417, "/ACMRN123456/V200912190833", ""},
    {Symbology::HibcCodablockF, "/ACMRN123456/V200912190833", ""},
    {Symbology::HibcAztec, "/ACMRN123456/V200912190833", ""},
    {Symbology::DotCode, "20[01]0", ""},
    {Symbology::HanXin, "Hanxin Code symbol", ""},
    {Symbology::Mailmark2D, "JGB 01Z999999900000001EC1A1AA1A0SN35TQ", ""},
    {Symbology::UpuS10, "EE876543216CA", ""},
    {Symbology::Mailmark4State, "1100000000000XY11", ""},
    {Symbology::AztecRune, "125", ""},
    {Symbology::Code32, "14352312", ""},
    {Symbology::Gs1_128Cc, "[99]1234-abcd", "[01]03312345678903"},
    {Symbology::DataBarOmniCc, "[99]1234-abcd", "3312345678903"},
    {Symbology::DataBarLimitedCc, "[21]abcdefghijklmnopqrst", "1311234567890"},
    {Symbology::DataBarExpandedCc, "[99]1234-abcd", "[01]93712345678904[3103]001234"},
    {Symbology::UpcACc, "[99]1234-abcd", "10111222333"},
    {Symbology::UpcECc, "[15]021231", "0121230"},
    {Symbology::DataBarStackedCc, "[99]1234-abcd", "0341234567890"},
    {Symbology::DataBarStackedOmniCc, "[99]1234-abcd", "0341234567890"},
    {Symbology::DataBarExpandedStackedCc, "[21]12345678", "[01]00012345678905[10]ABCDEF"},
    {Symbology::ChannelCode, "453678", ""},
    {Symbology::CodeOne, "1234567890123456789012", ""},
    {Symbology::GridMatrix, "AAT2556 1234", ""},
    {Symbology::UpnQr, "UPNQR Ljubljana", ""},
    {Symbology::Ultracode, "HEIMASIDA KENNARAHASKOLA", ""},
    {Symbology::RectangularMicroQr, "0123456", ""},
    {Symbology::Bc412, "AQQ45670", ""},
    {Symbology::DxFilmEdge, "79-7/21A", ""},
    {Symbology::Ean8Cc, "[99]1234-abcd", "1234567"},
    {Symbology::Ean13Cc, "[99]1234-abcd", "331234567890"},
};

// What a C program sets before ZBarcode_Encode.
struct Settings {
    int option1 = -1, option2 = 0, option3 = 0;
    float height = 0;
    int eci = 0;
    std::string primary;
};

struct Raw {
    std::unique_ptr<zint_symbol, decltype(&ZBarcode_Delete)> symbol{ZBarcode_Create(), ZBarcode_Delete};
    int result = 0;
    zint_symbol* operator->() const { return symbol.get(); }
};

template <std::size_t N>
static void setText(char (&field)[N], const char* text)
{
    assert(static_cast<std::size_t>(std::snprintf(field, N, "%s", text)) < N);
}

static void rawSet(const Raw& raw, Symbology symbology, int mode, const Settings& o)
{
    raw->symbology = static_cast<int>(symbology);
    raw->input_mode = mode;
    raw->option_1 = o.option1;
    raw->option_2 = o.option2;
    raw->option_3 = o.option3;
    raw->height = o.height;
    raw->eci = o.eci;
    setText(raw->primary, o.primary.c_str());
}

static void rawEncode(Raw& raw, std::string_view data)
{
    const std::string s(data); // with a NUL, which C needs for an empty one
    if (!s.empty() && s[0] == '(')
        raw->input_mode |= GS1PARENS_MODE;
    raw.result = ZBarcode_Encode(raw.symbol.get(), reinterpret_cast<const unsigned char*>(s.c_str()),
                                 static_cast<int>(s.size()));
}

static Raw rawEncode(Symbology symbology, std::string_view data, int mode = UNICODE_MODE, const Settings& o = {})
{
    Raw raw;
    rawSet(raw, symbology, mode, o);
    rawEncode(raw, data);
    return raw;
}

static Result<Code> encodeMode(Symbology symbology, std::string_view data, int mode, const Options& o = {})
{
    return mode == UNICODE_MODE ? encode(symbology, data, o)
           : mode == DATA_MODE  ? encodeBytes(symbology, data, o)
                                : encodeGs1(symbology, data, o);
}

static bool isError(const Error& e, errc code, std::string_view text = "")
{
    return e.code == code && e.code.category() == category() && e.message.find(text) != std::string::npos;
}

template <class T>
static bool failsWith(const Result<T>& r, errc code, std::string_view text = "")
{
    return !r && isError(r.error(), code, text);
}

static void assertSame(const Code& code, const Raw& raw)
{
    assert(code.width() == raw->width && code.rows() == raw->rows && code.width() > 0 && code.rows() > 0);
    assert(static_cast<int>(code.symbology()) == raw->symbology);
    assert(code.text() == std::string_view(reinterpret_cast<const char*>(raw->text)));
    float height = 0;
    for (int y = 0; y < raw->rows; ++y) {
        for (int x = 0; x < raw->width; ++x) {
            const int c = raw->symbology == BARCODE_ULTRA ? raw->encoded_data[y][x] % 8 // 0 none, 8 white
                                                          : raw->encoded_data[y][x / 8] >> (x % 8) & 1;
            assert(code.at(x, y) == (c != 0));
        }
        assert(raw->row_height[y] == 0 || code.rowHeight(y) == raw->row_height[y]);
        height += code.rowHeight(y);
    }
    assert(std::fabs(height - raw->height) < 0.01f * raw->height);
}

// The same result as C, or the deliberate difference 1.
static void assertSame(const Result<Code>& code, const Raw& raw)
{
    if (raw.result == ZINT_WARN_INVALID_OPTION) {
        assert(std::string_view(raw->errtxt).substr(0, 7) == "Warning");
        assert(!code && isError(code.error(), errc::invalid_option));
        assert(code.error().message == "Error" + std::string(raw->errtxt).substr(7));
    } else if (raw.result >= ZINT_ERROR) {
        assert(!code && code.error().code.value() == raw.result && code.error().code.category() == category());
        assert(code.error().message == raw->errtxt && !code.error().message.empty());
    } else {
        assert(code);
        assertSame(*code, raw);
        // Difference 13: one more about a composite symbol with a low linear part.
        const bool low = ZBarcode_Cap(raw->symbology, ZINT_CAP_COMPOSITE) && code->rowHeight(code->rows() - 1) < 5;
        assert(low || code->warnings().empty() == (raw.result == 0));
        if (raw.result != 0)
            assert(code->warnings()[0].code.value() == raw.result && code->warnings()[0].message == raw->errtxt);
    }
}

static Options optionsOf(const Sample& s)
{
    Options o;
    if (*s.linear) {
        CompositeOptions c;
        c.linear = s.linear;
        o.specific = c;
    }
    return o;
}

static Settings settingsOf(const Sample& s)
{
    Settings o;
    o.primary = s.linear;
    return o;
}

static void testEverySymbology()
{
    for (int id = -2; id <= BARCODE_LAST + 2; ++id) {
        const bool listed = std::any_of(std::begin(samples), std::end(samples),
                                        [&](const Sample& s) { return static_cast<int>(s.symbology) == id; });
        const bool legacy = id == BARCODE_EANX || id == BARCODE_EANX_CHK || id == BARCODE_EANX_CC;
        assert(listed == (ZBarcode_ValidID(id) && !legacy)); // nothing of zint is missing in the enum
        if (!ZBarcode_ValidID(id)) {
            assert(failsWith(encode(static_cast<Symbology>(id), "12"), errc::invalid_option, "unknown symbology"));
            if (id != 27) // difference 4
                assert(rawEncode(static_cast<Symbology>(id), "12").result != ZINT_ERROR_INVALID_OPTION);
        }
    }

    for (const Sample& s : samples) {
        const auto code = encode(s.symbology, s.text, optionsOf(s));
        assert(code); // the samples are good
        assertSame(code, rawEncode(s.symbology, s.text, UNICODE_MODE, settingsOf(s)));

        using namespace std::string_view_literals;
        const std::string longText(ZINT_MAX_DATA_LEN + 1, '1');
        const std::string_view bad[] = {
            ""sv, " "sv, "A"sv, "0"sv, "-"sv, "\0"sv, "1\0" "2"sv, "12\0"sv, "\x7f"sv, "12+34+56"sv, "+12"sv, "(01)12"sv,
            "\xc3"sv, "\xff\xfe"sv, "12\x80"sv, "\xed\xa0\x80"sv, "\xef\xbb\xbf"sv, "\xef\xbb\xbf""12"sv, "Za\xc5\xbc\xc3\xb3\xc5\x82\xc4\x87"sv,
            "\xe6\xbc\xa2\xe5\xad\x97"sv, "\xf0\x9f\x98\x80"sv, "[01]12345678901234"sv, "[01]09501101530004"sv, "[99999]1"sv,
            "[01"sv, "[10]"sv, "[[10]]1"sv, "\\"sv, "\\^A12"sv, "A1B"sv, "9999999999999"sv, "<&\"'>"sv, longText};
        for (const int mode : {UNICODE_MODE, DATA_MODE, GS1_MODE})
            for (const std::string_view text : bad)
                if (s.symbology != Symbology::CodablockF || text.size() <= 5452) // difference 15
                    assertSame(encodeMode(s.symbology, text, mode, optionsOf(s)), rawEncode(s.symbology, text, mode, settingsOf(s)));
        assert(failsWith(encode(s.symbology, longText, optionsOf(s)), errc::too_long));
        assert(failsWith(encode(s.symbology, std::string(100000, '1'), optionsOf(s)), errc::too_long));
        assert(failsWith(encode(s.symbology, std::string_view(), optionsOf(s)), errc::invalid_data)); // data() is NULL
        assert(failsWith(encodeBytes(s.symbology, Input(), optionsOf(s)), errc::invalid_data));
        assert(failsWith(encode(s.symbology, "\xff", optionsOf(s)), errc::invalid_data, "UTF-8"));
    }

    if constexpr (sizeof(std::size_t) > 4) { // a size that is 2 when cut to an int; nothing reads that far
        const auto huge = static_cast<std::size_t>((1ull << 32) + 2);
        assert(failsWith(encode(Symbology::QrCode, std::string_view("12345", huge)), errc::too_long));
    }
}

// The longest text that fits and one byte more, for each symbology and each of its kinds of text.
static void testLengthLimits()
{
    int limits = 0;
    for (const Sample& s : samples)
        for (const char* unit : {"1", "A", "D", "\xc3\xa9", "[20]12", "[21]A"}) {
            const auto times = [&](int n) {
                std::string t;
                for (int i = 0; i < n; ++i)
                    t += unit;
                return t;
            };
            const int size = static_cast<int>(std::strlen(unit));
            int fits = 0, over = (ZINT_MAX_DATA_LEN + size) / size;
            while (fits + 1 < over) {
                const int n = (fits + over) / 2;
                (rawEncode(s.symbology, times(n), UNICODE_MODE, settingsOf(s)).result == ZINT_ERROR_TOO_LONG ? over : fits) = n;
            }
            for (const int n : {fits, over})
                if (n > 0 && !(s.symbology == Symbology::Gs1_128 && n * size == 256) && // differences 7 and 15
                    !(s.symbology == Symbology::CodablockF && n * size > 5452)) {
                    const auto raw = rawEncode(s.symbology, times(n), UNICODE_MODE, settingsOf(s));
                    assertSame(encode(s.symbology, times(n), optionsOf(s)), raw);
                    limits += n == over && raw.result == ZINT_ERROR_TOO_LONG;
                }
        }
    assert(limits > 300); // the search found the limits, not just other errors

    // Difference 7: 256 bytes that fit in 102 characters of Code 128.
    std::string gs1;
    while (gs1.size() < 240)
        gs1 += "[20]12";
    gs1 += "[10]";
    assert(encode(Symbology::Gs1_128, gs1 + std::string(255 - gs1.size(), '1')));
    assert(failsWith(encode(Symbology::Gs1_128, gs1 + std::string(256 - gs1.size(), '1')), errc::too_long, "255"));

    // C looks at the length first and drops the BOM later.
    const std::string bom = "\xef\xbb\xbf", most = gs1 + std::string(255 - gs1.size(), '1');
    assert(failsWith(encode(Symbology::Gs1_128, bom + most + '1'), errc::too_long, "255"));
    assert(encode(Symbology::Gs1_128, bom + most)->bitmap());
    assert(encode(Symbology::Gs1_128, bom + "(01)09501101530003")->text() == "(01)09501101530003");
    assert(failsWith(encodeBytes(Symbology::Gs1_128, bom + most), errc::too_long)); // bytes have no BOM

    // Difference 15.
    assert(encode(Symbology::CodablockF, std::string(5452, '1')) && encode(Symbology::CodablockF, bom + std::string(5452, '1')));
    assert(failsWith(encode(Symbology::CodablockF, std::string(5453, '1')), errc::too_long, "5452"));
    assert(rawEncode(Symbology::CodablockF, std::string(5453, '1')).result == ZINT_ERROR_TOO_LONG);
}

// Differences 13 and 14.
static void testComposites()
{
    CompositeOptions o;
    o.linear = "331234567890";
    const std::string data = "[91]" + std::string(90, 'A');
    const auto low = encode(Symbology::Ean13Cc, data, o);
    assert(low && low->rowHeight(low->rows() - 1) < 1 && low->warnings().size() == 1 &&
           isError(low->warnings()[0], errc::noncompliant, "too little height for the linear code"));
    const auto four = encode(Symbology::Ean13Cc, "[91]" + std::string(60, 'A'), o); // modules
    assert(four && four->rowHeight(four->rows() - 1) == 4 && four->warnings().size() == 1);
    assert(encode(Symbology::Ean13Cc, "[91]" + std::string(40, 'A'), o)->warnings().empty()); // 20 modules

    // Difference 8, with the add-on in the linear part.
    CompositeOptions addOn;
    addOn.linear = "331234567890+12";
    Style noText;
    noText.text = false;
    assert(failsWith(encode(Symbology::Ean13Cc, data, addOn)->bitmap(noText), errc::invalid_option, "4 modules"));
    Options high(o);
    high.height = 120;
    const auto good = encode(Symbology::Ean13Cc, data, high);
    assert(good && good->rowHeight(good->rows() - 1) > 50 && good->warnings().empty());

#ifndef __SANITIZE_ADDRESS__ // CI has UBSan with it, which reports that C indexes past the end of a row here
    o.type = CompositeOptions::Type::C;
    o.linear = "[91]" + std::string(90, 'A') + "[92]AAAA";
    assert(failsWith(encode(Symbology::Gs1_128Cc, "[99]1234-abcd", o), errc::too_long, "1152 modules"));
    o.linear.pop_back();
    assert(encode(Symbology::Gs1_128Cc, "[99]1234-abcd", o));
#endif
}

static void testCheckDigits()
{
    const struct {
        Symbology symbology;
        std::string before, after;
        bool warns; // C only warns about a wrong one inside GS1 data
    } codes[] = {
        {Symbology::Ean13, "590123412345", "", false},     {Symbology::Ean8, "1234567", "", false},
        {Symbology::Ean13, "590123412345", "+12", false},  {Symbology::UpcA, "72527270270", "", false},
        {Symbology::UpcAWithCheck, "72527270270", "", false}, {Symbology::UpcEWithCheck, "0123456", "", false},
        {Symbology::Isbn, "978929505512", "", false},      {Symbology::Isbn, "007232", "4", false},
        {Symbology::Itf14, "9212320967145", "", false},    {Symbology::Ean14, "9889876543210", "", false},
        {Symbology::Nve18, "37612345000001003", "", false}, {Symbology::Pzn, "2758089", "", false},
        {Symbology::DataBarOmni, "0950110153001", "", false}, {Symbology::DataBarLimited, "0950110153001", "", false},
        {Symbology::DataBarStacked, "0950110153001", "", false}, {Symbology::Vin, "2FTPX28L", "XCA15511", false},
        {Symbology::UpuS10, "EE87654321", "CA", false},    {Symbology::Gs1_128, "[01]0950110153000", "", true},
        {Symbology::DataMatrix, "[01]0950110153000", "", true}};
    for (const auto& c : codes) {
        int good = 0;
        for (char digit = '0'; digit <= '9'; ++digit) {
            const std::string text = c.before + digit + c.after;
            const int mode = c.warns ? GS1_MODE : UNICODE_MODE;
            const auto code = encodeMode(c.symbology, text, mode);
            assertSame(code, rawEncode(c.symbology, text, mode));
            good += code && code->warnings().empty();
            if (c.warns)
                assert(code && (code->warnings().empty() || isError(code->warnings()[0], errc::noncompliant)));
        }
        assert(good == 1 || c.symbology == Symbology::Isbn);
    }
    assert(failsWith(encode(Symbology::Ean13, "5901234123458"), errc::invalid_check, "expecting '7'"));

    // Difference 1, in the data: C drops the first digit of this UPC-E.
    assert(rawEncode(Symbology::UpcE, "2123456").result == ZINT_WARN_INVALID_OPTION);
    assert(failsWith(encode(Symbology::UpcE, "2123456"), errc::invalid_option, "Error 851: Ignoring first digit"));
}

// Differences 1 and 3.
static void testWarnings()
{
    const std::string polish = "Za\xc5\xbc\xc3\xb3\xc5\x82\xc4\x87";
    const auto qr = encode(Symbology::QrCode, polish);
    assert(qr && qr->warnings().size() == 1 && isError(qr->warnings()[0], errc::uses_eci, "Warning 222: Encoded data includes ECI 4"));
    Options utf8;
    utf8.eci = 26;
    const auto asked = encode(Symbology::QrCode, polish, utf8);
    assert(asked && asked->warnings().empty());
    Settings s;
    s.eci = 26;
    assertSame(asked, rawEncode(Symbology::QrCode, polish, UNICODE_MODE, s));
    for (const int eci : {-1, 1, 2, 3, 14, 899, 811800, 999999, 1000000})
        for (const Symbology symbology : {Symbology::QrCode, Symbology::Pdf417, Symbology::Code128, Symbology::Aztec}) {
            Options o;
            o.eci = s.eci = eci;
            assertSame(encode(symbology, "abc", o), rawEncode(symbology, "abc", UNICODE_MODE, s));
        }

    // The ECI that zint adds, then the same one asked for: the same symbol, and nothing more to warn about.
    int added = 0;
    for (const Sample& sample : samples) {
        const auto code = encode(sample.symbology, polish);
        if (code && !code->warnings().empty() && code->warnings()[0].code == errc::uses_eci) {
            const std::string& message = code->warnings()[0].message;
            Options same;
            same.eci = std::stoi(message.substr(message.rfind(' ')));
            const auto again = encode(sample.symbology, polish, same);
            assert(code->warnings().size() == 1 && again && again->warnings().empty() && *again->svg() == *code->svg());
            ++added;
        }
    }
    assert(added >= 10);

    // More rows than asked for, and an ECI: C tells only about the ECI.
    Pdf417Options pdf;
    pdf.rows = 3;
    s = {};
    s.option3 = 3;
    std::string text(600, 'a');
    assert(rawEncode(Symbology::Pdf417, text, UNICODE_MODE, s).result == ZINT_WARN_INVALID_OPTION);
    assert(failsWith(encode(Symbology::Pdf417, text, pdf), errc::invalid_option, "Error 746: Number of rows increased"));
    text += polish;
    assert(rawEncode(Symbology::Pdf417, text, UNICODE_MODE, s).result == ZINT_WARN_USES_ECI);
    assert(failsWith(encode(Symbology::Pdf417, text, pdf), errc::invalid_option, "Error 746: Number of rows increased"));

    // Rows lower than the standard allows, and an ECI.
    Options low;
    low.height = 10;
    s = {};
    s.height = 10;
    const auto both = encode(Symbology::Pdf417, polish, low);
    assert(both && both->warnings().size() == 2 && isError(both->warnings()[0], errc::uses_eci) &&
           isError(both->warnings()[1], errc::noncompliant, "Warning 247: Height not compliant"));
    assertSame(both, rawEncode(Symbology::Pdf417, polish, UNICODE_MODE, s));

    // CC-B in place of the CC-A asked for; the warning about the EAN-8 with an add-on hides it.
    CompositeOptions c;
    c.type = CompositeOptions::Type::A;
    c.linear = "1234567+12";
    s = {};
    s.option1 = 1;
    s.primary = c.linear;
    const std::string data = "[21]ABCDEFGHIJKLMNOPQRST[10]ABCDEFGHIJKLMNOPQRST[91]ABCDEFGHIJKLMNOPQRST";
    const auto raw = rawEncode(Symbology::Ean8Cc, data, UNICODE_MODE, s);
    assert(raw.result == ZINT_WARN_NONCOMPLIANT && raw->option_1 == 2);
    assert(failsWith(encode(Symbology::Ean8Cc, data, c), errc::invalid_option, "type of composite symbol"));
}

// The same symbol as C makes with these values of option_1, option_2 and option_3.
static void same(Symbology symbology, std::string_view text, const Options& o, int option1, int option2, int option3 = 0)
{
    Settings s;
    s.option1 = option1;
    s.option2 = option2;
    s.option3 = option3;
    if (const auto* c = std::get_if<CompositeOptions>(&o.specific))
        s.primary = c->linear;
    assertSame(encode(symbology, text, o), rawEncode(symbology, text, UNICODE_MODE, s));
}

// The wrapper refuses it; C takes it, or gives another error.
static void refused(Symbology symbology, std::string_view text, const Options& o, std::string_view why)
{
    assert(failsWith(encode(symbology, text, o), errc::invalid_option, why));
}

static void testOptions()
{
    using S = Symbology;
    for (const S s : {S::QrCode, S::HibcQrCode}) {
        using Level = QrOptions::Level;
        QrOptions o;
        for (const Level level : {Level::Auto, Level::L, Level::M, Level::Q, Level::H})
            for (const int version : {0, 1, 2, 7, 40})
                for (int mask = -1; mask <= 7; mask += 4) {
                    o.level = level;
                    o.version = version;
                    o.mask = mask;
                    same(s, "ALA MA KOTA 1234567890", o, static_cast<int>(level), version, (mask + 1) << 8);
                }
        for (const int version : {-1, 41, INT_MIN, INT_MAX}) {
            o = {};
            o.version = version;
            refused(s, "12", o, "version");
            Settings raw;
            raw.option2 = version;
            assert(rawEncode(s, "12", UNICODE_MODE, raw).result == 0); // difference 2
        }
        for (const int mask : {-2, 8, INT_MAX}) {
            o = {};
            o.mask = mask;
            refused(s, "12", o, "mask");
        }
        for (const int level : {-2, 0, 5}) {
            o = {};
            o.level = static_cast<Level>(level);
            refused(s, "12", o, "level");
        }
    }
    {
        using Level = MicroQrOptions::Level;
        MicroQrOptions o;
        for (const Level level : {Level::Auto, Level::L, Level::M, Level::Q})
            for (o.version = 0; o.version <= 4; ++o.version) {
                o.level = level;
                same(S::MicroQr, "12345", o, static_cast<int>(level), o.version);
            }
        o = {};
        for (const int version : {-1, 5}) {
            o.version = version;
            refused(S::MicroQr, "12", o, "version");
        }
        o = {};
        o.level = static_cast<Level>(4);
        refused(S::MicroQr, "12", o, "level");
    }
    {
        using Level = RectangularMicroQrOptions::Level;
        RectangularMicroQrOptions o;
        for (const Level level : {Level::Auto, Level::M, Level::H})
            for (o.version = 0; o.version <= 32; ++o.version) {
                o.level = level;
                same(S::RectangularMicroQr, "12345678", o, static_cast<int>(level), o.version);
            }
        o = {};
        for (const int version : {-1, 33}) {
            o.version = version;
            refused(S::RectangularMicroQr, "12", o, "version");
        }
        o = {};
        o.level = static_cast<Level>(3);
        refused(S::RectangularMicroQr, "12", o, "level");
    }
    for (const S s : {S::DataMatrix, S::HibcDataMatrix}) {
        using Shape = DataMatrixOptions::Shape;
        DataMatrixOptions o;
        for (o.size = 0; o.size <= 48; ++o.size)
            same(s, "ABC1234567890", o, -1, o.size);
        o.size = 0;
        for (const std::string& text : {std::string(11, 'A'), std::string(32, 'A')}) { // C has a rectangle, a DMRE for them
            o.shape = Shape::Square;
            same(s, text, o, -1, 0, DM_SQUARE);
            o.shape = Shape::AnyWithExtensions;
            same(s, text, o, -1, 0, DM_DMRE);
        }
        o.size = 3;
        refused(s, "12", o, "not both");
        o.shape = static_cast<Shape>(3);
        refused(s, "12", o, "shape");
        o.shape = Shape::Any;
        for (const int size : {-1, 49}) {
            o.size = size;
            refused(s, "12", o, "size");
        }
    }
    for (const S s : {S::Aztec, S::HibcAztec}) {
        using Correction = AztecOptions::Correction;
        AztecOptions o;
        for (o.size = 0; o.size <= 36; ++o.size)
            same(s, "ABC1234567890", o, -1, o.size);
        o.size = 0;
        for (int level = 1; level <= 4; ++level) {
            o.correction = static_cast<Correction>(level);
            same(s, "ABC1234567890", o, level, 0);
        }
        o.size = 5;
        refused(s, "12", o, "not both");
        o.size = 0;
        o.correction = static_cast<Correction>(5);
        refused(s, "12", o, "error correction");
        o.correction = Correction::Auto;
        for (const int size : {-1, 37}) {
            o.size = size;
            refused(s, "12", o, "size");
        }
    }
    for (const S s : {S::Pdf417, S::Pdf417Compact, S::HibcPdf417}) {
        Pdf417Options o;
        for (o.correction = -1; o.correction <= 8; ++o.correction)
            for (const int columns : {0, 1, 5, 30})
                for (const int rows : {0, 3, 20, 90}) {
                    o.columns = columns;
                    o.rows = rows;
                    same(s, "ABC1234567890", o, o.correction, columns, rows);
                }
        for (const int bad : {-2, 9}) {
            o = {};
            o.correction = bad;
            refused(s, "12", o, "error correction");
        }
        for (const int bad : {-1, 31}) {
            o = {};
            o.columns = bad;
            refused(s, "12", o, "columns");
        }
        for (const int bad : {-1, 1, 2, 91}) {
            o = {};
            o.rows = bad;
            refused(s, "12", o, "rows");
        }
    }
    for (const S s : {S::MicroPdf417, S::HibcMicroPdf417}) {
        MicroPdf417Options o;
        for (o.columns = 0; o.columns <= 4; ++o.columns)
            for (const char* text : {"ABC", "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ"}) // too long for one column
                same(s, text, o, -1, o.columns);
        for (const int bad : {-1, 5}) {
            o.columns = bad;
            refused(s, "12", o, "columns");
        }
    }
    for (const S s : {S::CodablockF, S::HibcCodablockF}) {
        CodablockOptions o;
        const char* text = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        int wider = 0;
        for (const int rows : {0, 2, 3, 9, 44})
            for (const int columns : {0, 9, 12, 30, 67}) {
                o.rows = rows;
                o.columns = columns;
                Settings c;
                c.option1 = rows == 0 ? -1 : rows;
                c.option2 = columns;
                const auto raw = rawEncode(s, text, UNICODE_MODE, c);
                if (raw.result == 0 && columns != 0 && raw->option_2 != columns) { // difference 2, without a word from C
                    ++wider;
                    refused(s, text, o, "does not fit in the rows and columns");
                } else {
                    assertSame(encode(s, text, o), raw);
                    assert(rows == 0 || raw->rows == rows);
                }
            }
        assert(wider > 0);
        for (const int bad : {-1, 1, 45}) {
            o = {};
            o.rows = bad;
            refused(s, "12", o, "rows");
        }
        for (const int bad : {-1, 8, 68}) {
            o = {};
            o.columns = bad;
            refused(s, "12", o, "columns");
        }
    }
    for (const S s : {S::Code16K, S::Code49}) {
        const int most = s == S::Code16K ? 16 : 8;
        MinRowsOptions o;
        same(s, "ABC", o, -1, 0);
        for (o.minRows = 2; o.minRows <= most; ++o.minRows)
            same(s, "ABC", o, o.minRows, 0);
        for (const int bad : {-1, 1, most + 1}) {
            o.minRows = bad;
            refused(s, "12", o, "rows");
        }
    }
    {
        const char* text = "[01]98898765432106[3202]012345[15]991231";
        DataBarStackedOptions o;
        for (o.columns = 0; o.columns <= 11; ++o.columns)
            same(S::DataBarExpandedStacked, text, o, -1, o.columns);
        o.columns = 0;
        for (o.maxRows = 2; o.maxRows <= 11; ++o.maxRows)
            same(S::DataBarExpandedStacked, text, o, -1, 0, o.maxRows);
        o.maxRows = 2;
        o.columns = 2;
        refused(S::DataBarExpandedStacked, text, o, "not both");
        for (const int bad : {-1, 1, 12}) {
            o.columns = 0;
            o.maxRows = bad;
            refused(S::DataBarExpandedStacked, text, o, "rows");
            o.maxRows = 0;
            o.columns = bad == 1 ? 12 : bad;
            refused(S::DataBarExpandedStacked, text, o, "columns");
        }
    }
    {
        using Check = CheckDigitOptions::Check;
        CheckDigitOptions o;
        for (const S s : {S::Code39, S::Code39Extended, S::Logmars, S::Codabar, S::C25Standard, S::C25Interleaved, S::C25Iata,
                          S::C25DataLogic, S::C25Industrial, S::Code93, S::Plessey}) {
            const bool always = s == S::Code93 || s == S::Plessey;
            const char* text = s == S::Codabar ? "A1234B" : "123456";
            const auto length = [&](Check check) {
                o.check = check;
                const auto code = encode(s, text, o);
                assert(code);
                return std::pair<int, std::size_t>(code->width(), code->text().size());
            };
            const auto plain = length(Check::Auto), hidden = length(Check::Hidden), shown = length(Check::Shown);
            assert(hidden.first == shown.first && hidden.second < shown.second); // the same bars, another text
            assert(always ? hidden == plain : hidden.first > plain.first && hidden.second <= plain.second + 1);
            o.check = Check::Shown;
            same(s, text, o, -1, s == S::Codabar ? 2 : 1);
            o.check = Check::Hidden;
            same(s, text, o, -1, always ? 0 : s == S::Codabar ? 1 : 2);
            o.check = Check::Off;
            if (always)
                refused(s, text, o, "always has check digits");
            else
                assert(length(Check::Off) == plain);
            o.check = static_cast<Check>(4);
            refused(s, text, o, "check digit");
        }
    }
    {
        Code11Options o;
        for (o.checkDigits = 0; o.checkDigits <= 2; ++o.checkDigits) {
            same(S::Code11, "123-45", o, -1, (2 - o.checkDigits));
            assert(encode(S::Code11, "123-45", o)->text().size() == 6u + static_cast<unsigned>(o.checkDigits));
        }
        for (const int bad : {-1, 3}) {
            o.checkDigits = bad;
            refused(S::Code11, "12", o, "check digits");
        }
    }
    {
        using Check = MsiPlesseyOptions::Check;
        MsiPlesseyOptions o;
        for (int check = 0; check <= 6; ++check) {
            o.check = static_cast<Check>(check);
            o.shown = true;
            same(S::MsiPlessey, "6502", o, -1, check);
            o.shown = false;
            same(S::MsiPlessey, "6502", o, -1, check == 0 ? 0 : check + 10);
            assert(encode(S::MsiPlessey, "6502", o)->text() == "6502");
        }
        for (const int bad : {-1, 7}) {
            o.check = static_cast<Check>(bad);
            refused(S::MsiPlessey, "12", o, "check digits");
        }
    }
    {
        using Type = CompositeOptions::Type;
        CompositeOptions o;
        for (int type = 0; type <= 3; ++type) {
            o.type = static_cast<Type>(type);
            o.linear = "[01]03312345678903";
            same(S::Gs1_128Cc, "[99]1234-abcd", o, type == 0 ? -1 : type, 0);
            o.linear = "331234567890";
            same(S::Ean13Cc, "[99]1234-abcd", o, type == 0 ? -1 : type, 0); // C is an error here
            for (const char* linear : {"", "3312345678901", "33123456789a", "33123456789012345678", "331234567890+12"}) {
                o.linear = linear;
                same(S::Ean13Cc, "[99]1234-abcd", o, type == 0 ? -1 : type, 0);
            }
        }
        o = {};
        o.linear = "[21]" + std::string(123, 'A');
        same(S::Gs1_128Cc, "[99]1234-abcd", o, -1, 0);
        o.linear += 'A'; // difference 10
        refused(S::Gs1_128Cc, "[99]1234-abcd", o, "over 127 bytes");
        o.linear = std::string("331234\0" "567890", 13);
        refused(S::Ean13Cc, "[99]1234-abcd", o, "NUL");
        o.linear = "331234567890";
        o.type = static_cast<Type>(4);
        refused(S::Ean13Cc, "[99]1234-abcd", o, "composite");
        assert(failsWith(encode(S::Ean13Cc, "[99]1234-abcd"), errc::invalid_data, "No primary"));
    }
    {
        const auto maxi = [](const MaxiCodeOptions& o, int mode, const char* primary) {
            Settings s;
            s.option1 = mode;
            s.primary = primary;
            assertSame(encode(S::MaxiCode, "ABC", o), rawEncode(S::MaxiCode, "ABC", UNICODE_MODE, s));
        };
        MaxiCodeOptions o;
        maxi(o, 4, "");
        o.moreCorrection = true;
        maxi(o, 5, "");
        o.postcode = "12";
        refused(S::MaxiCode, "ABC", o, "postcode");
        o.moreCorrection = false;
        o.country = 616;
        o.service = 1;
        maxi(o, 2, "12616001");
        o.postcode = "999999999";
        maxi(o, 2, "999999999616001");
        o.postcode = "B1050";
        maxi(o, 3, "B1050616001");
        o.postcode = "00 950"; // between digits C would cut it at the space
        maxi(o, 3, "00 950616001");
        o.postcode = "B\x01";
        assert(failsWith(encode(S::MaxiCode, "ABC", o), errc::invalid_data, "postcode"));
        for (const char* bad : {"1234567890", "B105012", "00-950 "}) { // difference 10
            o.postcode = bad;
            refused(S::MaxiCode, "ABC", o, "over 9 digits or 6 other");
        }
        o.postcode = "123";
        for (const int bad : {-1, 1000, INT_MAX}) {
            o.country = bad;
            refused(S::MaxiCode, "ABC", o, "0..999");
            o.country = 616;
            o.service = bad;
            refused(S::MaxiCode, "ABC", o, "0..999");
            o.service = 1;
        }
        o.postcode.clear();
        refused(S::MaxiCode, "ABC", o, "needs a postcode");
    }

    // Options of another symbology (difference 2), for every pair.
    const std::pair<Options, std::vector<S>> owners[] = {
        {QrOptions(), {S::QrCode, S::HibcQrCode}},
        {MicroQrOptions(), {S::MicroQr}},
        {RectangularMicroQrOptions(), {S::RectangularMicroQr}},
        {DataMatrixOptions(), {S::DataMatrix, S::HibcDataMatrix}},
        {AztecOptions(), {S::Aztec, S::HibcAztec}},
        {Pdf417Options(), {S::Pdf417, S::Pdf417Compact, S::HibcPdf417}},
        {MicroPdf417Options(), {S::MicroPdf417, S::HibcMicroPdf417}},
        {CodablockOptions(), {S::CodablockF, S::HibcCodablockF}},
        {MinRowsOptions(), {S::Code16K, S::Code49}},
        {DataBarStackedOptions(), {S::DataBarExpandedStacked}},
        {CheckDigitOptions(), {S::Code39, S::Code39Extended, S::Logmars, S::Codabar, S::C25Standard, S::C25Interleaved,
                               S::C25Iata, S::C25DataLogic, S::C25Industrial, S::Code93, S::Plessey}},
        {Code11Options(), {S::Code11}},
        {MsiPlesseyOptions(), {S::MsiPlessey}},
        {MaxiCodeOptions(), {S::MaxiCode}},
    };
    static_assert(std::variant_size_v<Options::Specific> == std::size(owners) + 2); // and none, and CompositeOptions
    for (const auto& [o, symbologies] : owners)
        for (const Sample& s : samples)
            if (std::find(symbologies.begin(), symbologies.end(), s.symbology) == symbologies.end())
                refused(s.symbology, s.text, o, "another symbology");
            else
                assert(encode(s.symbology, s.text, o));
    for (const Sample& s : samples)
        if (!*s.linear)
            refused(s.symbology, s.text, CompositeOptions(), "another symbology");
}

static void testHeight()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    int refusals = 0;
    for (const Sample& s : samples) {
        const bool matrix = ZBarcode_Cap(static_cast<int>(s.symbology), ZINT_CAP_FIXED_RATIO) != 0;
        for (const float height : {nan, inf, -inf, -1.0f, -FLT_MIN, 2000.1f, FLT_MAX, FLT_MIN, 0.1f, 5.0f, 33.3f, 150.0f, 2000.0f}) {
            Options o = optionsOf(s);
            o.height = height;
            const auto code = encode(s.symbology, s.text, o);
            if (std::isnan(height)) {
                assert(failsWith(code, errc::invalid_option, "not a number")); // difference 5
                continue;
            }
            Settings c = settingsOf(s);
            c.height = height;
            const auto raw = rawEncode(s.symbology, s.text, UNICODE_MODE, c);
            if (matrix)
                assert(failsWith(code, errc::invalid_option, "matrix")); // difference 6
            else if (raw.result < ZINT_ERROR && std::fabs(raw->height - height) > height / 1000) {
                assert(failsWith(code, errc::invalid_option, "too small"));
                ++refusals;
            } else
                assertSame(code, raw);
        }
    }
    assert(refusals > 100);
}

struct Drawing { // a Style, and the same for C
    Style style;
    int flags;
    int border;
    const char *foreground, *background;
};

static std::vector<Drawing> drawings()
{
    std::vector<Drawing> all(7, {Style(), BARCODE_QUIET_ZONES, 0, "000000", "FFFFFF"});
    all[1].style.quietZone = false;
    all[1].flags = BARCODE_NO_QUIET_ZONES;
    all[1].style.scale = 1.5f;
    all[2].style.scale = 1.3f; // not a multiple of 0.5: C scales the finished bitmap
    all[2].style.rotation = Rotation::Right90;
    all[2].style.foreground = {0x12, 0xab, 0};
    all[2].foreground = "12AB00";
    all[3].style.border = Border::Box;
    all[3].style.borderWidth = 3;
    all[3].border = 3;
    all[3].flags |= BARCODE_BOX;
    all[3].style.marginX = 7;
    all[3].style.marginY = 2;
    all[3].style.background = Colour{1, 2, 255};
    all[3].background = "0102FF";
    all[4].style.border = Border::Bars;
    all[4].style.borderWidth = all[4].border = 1;
    all[4].flags |= BARCODE_BIND;
    all[4].style.rotation = Rotation::Left90;
    all[4].style.text = false;
    all[5].style.border = Border::TopBar;
    all[5].style.borderWidth = all[5].border = 100;
    all[5].flags |= BARCODE_BIND_TOP;
    all[5].style.rotation = Rotation::UpsideDown;
    all[6].style.scale = 0.5f;
    all[6].style.text = false;
    return all;
}

static Raw rawPrepare(const Sample& s, const Drawing& d)
{
    Raw raw;
    rawSet(raw, s.symbology, UNICODE_MODE, settingsOf(s));
    raw->scale = d.style.scale;
    raw->show_hrt = d.style.text;
    raw->whitespace_width = d.style.marginX;
    raw->whitespace_height = d.style.marginY;
    raw->border_width = d.border;
    raw->output_options = d.flags | (d.style.embedFont ? EMBED_VECTOR_FONT : 0);
    setText(raw->fgcolour, d.foreground);
    setText(raw->bgcolour, d.background);
    return raw;
}

// The content of the file that C makes, "" for an error.
static std::string rawFile(const Sample& s, const Drawing& d, const char* name)
{
    auto raw = rawPrepare(s, d);
    raw->output_options |= BARCODE_MEMORY_FILE;
    setText(raw->outfile, name);
    rawEncode(raw, s.text);
    assert(raw.result < ZINT_ERROR);
    return ZBarcode_Print(raw.symbol.get(), static_cast<int>(d.style.rotation)) == 0
               ? std::string(reinterpret_cast<char*>(raw->memfile), static_cast<std::size_t>(raw->memfile_size))
               : "";
}

static std::string readFile(const std::filesystem::path& name)
{
    std::ifstream in(name, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

static void testDrawings()
{
    const auto all = drawings();
    for (const Sample& s : samples)
        for (const Drawing& d : all) {
            const auto code = encode(s.symbology, s.text, optionsOf(s));
            assert(code);
            const auto svg = code->svg(d.style);
            assert(svg && !svg->empty() && *svg == rawFile(s, d, "x.svg"));

            auto raw = rawPrepare(s, d);
            rawEncode(raw, s.text);
            const int result = ZBarcode_Buffer(raw.symbol.get(), static_cast<int>(d.style.rotation));
            const auto rgb = code->bitmap(d.style), grey = code->greyBitmap(d.style);
            if (s.symbology == Symbology::DotCode && d.style.scale < 1) { // difference 9
                assert(result == 0 && failsWith(rgb, errc::invalid_option, "scale is not in 1.0..200"));
                continue;
            }
            assert(result == 0 && rgb && grey);
            const auto pixels = static_cast<std::size_t>(raw->bitmap_width * raw->bitmap_height);
            assert(rgb->width == raw->bitmap_width && rgb->height == raw->bitmap_height && rgb->pixels.size() == 3 * pixels);
            assert(std::memcmp(rgb->pixels.data(), raw->bitmap, 3 * pixels) == 0);
            assert(grey->width == rgb->width && grey->height == rgb->height && grey->pixels.size() == pixels);
            if (&d == &all[0] && s.symbology != Symbology::Ultracode)
                for (std::size_t i = 0; i < pixels; ++i)
                    assert(grey->pixels[i] == raw->bitmap[3 * i]); // black and white stay 0 and 255
        }

    // The border that the symbology asks for, and none.
    for (const Symbology symbology : {Symbology::Itf14, Symbology::Dpd, Symbology::CodablockF}) {
        const char* text = symbology == Symbology::Itf14 ? "9212320967145" : "000393206219912345678101040";
        const auto code = encode(symbology, text);
        assert(code);
        Style none;
        none.border = Border::Off;
        Drawing d{Style(), BARCODE_QUIET_ZONES, 0, "000000", "FFFFFF"};
        assert(*code->svg() == rawFile({symbology, text, ""}, d, "x.svg") && code->svg(none)->size() < code->svg()->size());
        if (symbology != Symbology::CodablockF) { // C draws no border when it has no width; Codablock F always gets one
            d.flags |= BARCODE_BOX;
            assert(*code->svg(none) == rawFile({symbology, text, ""}, d, "x.svg"));
        }
    }

    Style grey;
    grey.foreground = {255, 0, 0};
    grey.background = Colour{0, 255, 0};
    const auto shades = encode(Symbology::QrCode, "12")->greyBitmap(grey);
    for (const auto p : shades->pixels)
        assert(p == 76 || p == 149); // 0.299 and 0.587 of 255
}

static void testStyles()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    const auto ean = *encode(Symbology::Ean13, "5901234123457+12");
    const auto qr = *encode(Symbology::QrCode, "12");
    const auto maxi = *encode(Symbology::MaxiCode, "12");
    const auto name = "zint_test_style.gif";
    const auto bad = [&](const Code& code, const Style& s, std::string_view why) {
        assert(failsWith(code.svg(s), errc::invalid_option, why) && failsWith(code.bitmap(s), errc::invalid_option, why) &&
               failsWith(code.greyBitmap(s), errc::invalid_option, why) && failsWith(code.save(name, s), errc::invalid_option, why));
    };
    for (const float scale : {nan, inf, -inf, -1.0f, 0.0f, FLT_MIN, 0.09f, 200.1f, FLT_MAX}) { // differences 5 and 9
        Style s;
        s.scale = scale;
        for (const Code* code : {&ean, &qr, &maxi})
            bad(*code, s, "scale");
    }
    for (const int margin : {-1, 101, INT_MIN, INT_MAX}) {
        Style s;
        s.marginX = margin;
        bad(ean, s, "margin");
        s = {};
        s.marginY = margin;
        bad(ean, s, "margin");
    }
    for (const int width : {-1, 0, 101, INT_MAX})
        for (const Border border : {Border::Box, Border::Bars, Border::TopBar}) {
            Style s;
            s.border = border;
            s.borderWidth = width;
            bad(ean, s, "border");
            s.border = Border::Standard; // which has its own width
            assert(*ean.svg(s) == *ean.svg());
        }
    Style s;
    s.border = static_cast<Border>(5);
    bad(ean, s, "border");
    s = {};
    s.rotation = static_cast<Rotation>(45);
    bad(ean, s, "Invalid rotation angle");

    // Limits that differ between an SVG and a bitmap (difference 9).
    s = {};
    s.scale = 0.1f;
    assert(ean.svg(s) && failsWith(ean.bitmap(s), errc::invalid_option, "scale is not in 0.5..200"));
    s.scale = 0.5f;
    assert(failsWith(ean.bitmap(s), errc::invalid_option, "text needs a scale of 1") && qr.bitmap(s));
    s.text = false;
    assert(ean.bitmap(s) && ean.save(name, s));
    s.scale = 0.2f;
    assert(failsWith(qr.bitmap(s), errc::invalid_option, "scale") && !failsWith(maxi.bitmap(s), errc::invalid_option));

    // A MaxiCode of few pixels: the warning of C is an error.
    int distorted = 0;
    for (int i = 20; i <= 200; i += 5) {
        s = {};
        s.scale = static_cast<float>(i) / 100;
        auto raw = rawEncode(Symbology::MaxiCode, "12");
        raw->scale = s.scale;
        raw->output_options |= BARCODE_QUIET_ZONES;
        const int result = ZBarcode_Buffer(raw.symbol.get(), 0);
        const auto b = maxi.bitmap(s);
        assert(b.has_value() == (result == 0) && (b || (b.error().message == raw->errtxt && b.error().code.value() == result)));
        distorted += result == ZINT_WARN_NONCOMPLIANT;
    }
    assert(distorted > 0 && maxi.bitmap());

    // Transparent.
    s = {};
    s.background = std::nullopt;
    const Sample sample{Symbology::QrCode, "12", ""};
    const Drawing transparent{s, BARCODE_QUIET_ZONES, 0, "000000", "FFFFFF00"};
    assert(*qr.svg(s) == rawFile(sample, transparent, "x.svg") && *qr.svg(s) != *qr.svg());
    assert(failsWith(qr.bitmap(s), errc::invalid_option, "transparent") &&
           failsWith(qr.save("zint_test_style.bmp", s), errc::invalid_option, "transparent"));
    assert(qr.save(name, s) && readFile(name) == rawFile(sample, transparent, "x.gif"));

    // The font inside.
    s = {};
    s.embedFont = true;
    assert(*ean.svg(s) == rawFile({Symbology::Ean13, "5901234123457+12", ""}, {s, BARCODE_QUIET_ZONES, 0, "000000", "FFFFFF"}, "x.svg"));
    assert(ean.svg(s)->size() > ean.svg()->size() + 1000);

    // Over 1 GB: C says it has no memory. In a 32-bit program version 36 wraps to 262 MB, the EAN to 353 MB.
    s = {};
    s.scale = 200;
    for (const int version : {36, 40}) {
        QrOptions big;
        big.version = version;
        assert(failsWith(encode(Symbology::QrCode, "12", big)->bitmap(s), errc::memory));
        assert(failsWith(encode(Symbology::QrCode, "12", big)->save(name, s), errc::memory));
    }
    Options tall;
    tall.height = 250;
    assert(failsWith(encode(Symbology::Ean13, "5901234123457", tall)->bitmap(s), errc::memory));

    // Difference 8.
    for (const Symbology symbology : {Symbology::Ean13, Symbology::UpcA, Symbology::UpcE, Symbology::Ean8}) {
        Options low;
        low.height = 3.9f;
        s = {};
        s.text = false;
        const char* text = symbology == Symbology::UpcE || symbology == Symbology::Ean8 ? "123456+12" : "12345678901+12";
        assert(failsWith(encode(symbology, text, low)->bitmap(s), errc::invalid_option, "4 modules"));
        assert(encode(symbology, text, low)->svg(s));
        assert(encode(symbology, std::string_view(text).substr(0, 6), low)->bitmap(s));
        low.height = 4;
        for (const float scale : {0.5f, 1.0f, 1.7f, 10.0f}) {
            s.scale = scale;
            assert(encode(symbology, text, low)->bitmap(s));
        }
    }
    std::remove(name);
}

static void testSave()
{
    namespace fs = std::filesystem;
    const Sample sample{Symbology::Code128, "Ala ma kota", ""};
    const auto code = *encode(sample.symbology, sample.text);
    const Drawing plain{Style(), BARCODE_QUIET_ZONES, 0, "000000", "FFFFFF"};
    for (const char* extension : {".svg", ".gif", ".bmp", ".SVG", ".GIF", ".BMP"}) {
        fs::path name = "zint_test_";
        name += fs::path(L"\u017c\u00f3\u0142w"); // not in the code page of a Windows program
        name += extension;
        std::ofstream(name, std::ios::binary) << std::string(100000, 'x'); // an old, longer file
        assert(code.save(name));
        const std::string content = readFile(name);
        assert(content == rawFile(sample, plain, (std::string("x") + extension).c_str()) && content.size() > 100);
        fs::remove(name);
    }
    for (const char* name : {"", "zint_test", "zint_test.png", "zint_test.svg.txt", ".svg"})
        assert(failsWith(code.save(name), errc::invalid_option, "does not end with") && !fs::exists("zint_test.png"));
    assert(failsWith(code.save(std::string("zint_test.php\0.svg", 18)), errc::invalid_option, "NUL") && !fs::exists("zint_test.php"));
    assert(failsWith(code.save("zint_test_missing/x.svg"), errc::file_access) && !fs::exists("zint_test_missing")); // 12
    fs::create_directory("zint_test_directory.svg");
    assert(failsWith(code.save("zint_test_directory.svg"), errc::file_access));
    fs::remove("zint_test_directory.svg");

#ifdef __linux__ // a full disk, noticed only when the file is closed
    fs::remove("zint_test_full.svg");
    fs::create_symlink("/dev/full", "zint_test_full.svg");
    assert(failsWith(code.save("zint_test_full.svg"), errc::file_write));
    fs::remove("zint_test_full.svg");
#endif

    // Difference 11: 1151 modules of 2 * 30 pixels.
    Style wide;
    wide.scale = 30;
    wide.quietZone = false;
    Options low;
    low.height = 2;
    const auto daft = *encode(Symbology::Daft, std::string(576, 'T'), low);
    assert(failsWith(daft.save("zint_test_wide.gif", wide), errc::invalid_option, "65535") && !fs::exists("zint_test_wide.gif"));
    wide.rotation = Rotation::Right90;
    assert(failsWith(daft.save("zint_test_wide.gif", wide), errc::invalid_option, "65535"));
    wide.scale = 28; // 64456 pixels
    assert(daft.save("zint_test_wide.gif", wide) && fs::remove("zint_test_wide.gif"));
}

// Random changes of good data, the same for every run.
static void testRandom()
{
    std::mt19937 random(1);
    const auto below = [&](std::size_t n) { return static_cast<std::size_t>(random()) % n; };
    int good = 0;
    for (int i = 0; i < 3000; ++i) {
        const Sample& s = samples[below(std::size(samples))];
        std::string text = s.text;
        for (std::size_t changes = below(4); changes > 0 && !text.empty(); --changes) {
            const std::size_t at = below(text.size());
            switch (below(4)) {
            case 0: text[at] = static_cast<char>(below(256)); break;
            case 1: text[at] = text[below(text.size())]; break;
            case 2: text.insert(at, text.substr(0, 1 + below(40))); break;
            default: text.erase(at, 1 + below(3));
            }
        }
        if (s.symbology == Symbology::Gs1_128 && text.size() == 256)
            continue; // difference 7
        const int mode = static_cast<int>(below(3));
        const auto code = encodeMode(s.symbology, text, mode, optionsOf(s));
        assertSame(code, rawEncode(s.symbology, text, mode, settingsOf(s)));
        good += code.has_value();
    }
    assert(good > 500 && good < 2500);
}

static void testValue()
{
    Code a = *encode(Symbology::QrCode, "first"), b = *encode(Symbology::Code128, "second");
    const std::string svgA = *a.svg(), svgB = *b.svg();
    Code moved = std::move(a); // a copy: there is no empty Code
    assert(*moved.svg() == svgA && *a.svg() == svgA && a.width() == moved.width() && a.text().empty());
    a = b;
    assert(*a.svg() == svgB && *moved.svg() == svgA && a.text() == "second");
    Code& self = a;
    a = std::move(self);
    std::swap(a, moved);
    assert(*a.svg() == svgA && *moved.svg() == svgB);

    // Drawing changes nothing: the same after another style, and from many threads at once.
    Style other;
    other.scale = 3;
    other.border = Border::Box;
    assert(a.bitmap(other) && *a.svg() == svgA);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&, t] {
            for (int i = 0; i < 20; ++i) {
                assert(*(t % 2 ? a : moved).svg() == (t % 2 ? svgA : svgB));
                for (const Sample& s : {samples[static_cast<std::size_t>(i)], samples[static_cast<std::size_t>(i) + 60]})
                    assertSame(encode(s.symbology, s.text, optionsOf(s)), rawEncode(s.symbology, s.text, UNICODE_MODE, settingsOf(s)));
            }
        });
    for (auto& t : threads)
        t.join();
}

static void testErrors()
{
    try {
        orThrow(encode(Symbology::Ean13, "5901234123458"));
        assert(false);
    } catch (const std::system_error& e) {
        assert(e.code() == errc::invalid_check && std::string(e.what()).find("Error 275") != std::string::npos);
    }
    try {
        orThrow(encode(Symbology::Ean13, "5901234123457")->save("x.png"));
        assert(false);
    } catch (const std::system_error& e) {
        assert(e.code() == errc::invalid_option);
    }
    assert(orThrow(encode(Symbology::Ean13, "5901234123457")).text() == "5901234123457");
    assert(std::string(category().name()) == "zint" && category().message(0) == "unknown error");
    for (const errc e : {errc::text_truncated, errc::uses_eci, errc::noncompliant, errc::too_long, errc::invalid_data,
                         errc::invalid_check, errc::invalid_option, errc::encoding_problem, errc::file_access, errc::memory,
                         errc::file_write})
        assert(!make_error_code(e).message().empty() && make_error_code(e).message() != "unknown error");
}

static void testInput()
{
    const std::vector<std::uint8_t> bytes{'1', 0, 0xff, '2'};
    const auto fromVector = encodeBytes(Symbology::QrCode, bytes);
    assertSame(fromVector, rawEncode(Symbology::QrCode, std::string_view("1\0\xff" "2", 4), DATA_MODE));
    const std::string text("1\0\xff" "2", 4);
    assert(*encodeBytes(Symbology::QrCode, text)->svg() == *fromVector->svg());
    assert(*encodeBytes(Symbology::QrCode, "1\0\xff" "2")->svg() == *fromVector->svg()); // only the last NUL goes
    assert(*encodeBytes(Symbology::QrCode, {bytes.data(), bytes.size()})->svg() == *fromVector->svg());
    // Not a pointer or a buffer: how much of it is data?
    static_assert(!std::is_constructible_v<Input, const char*> && !std::is_constructible_v<Input, char*> &&
                  !std::is_constructible_v<Input, std::nullptr_t>);
    static_assert(!std::is_constructible_v<Input, char (&)[8]> && std::is_constructible_v<Input, const char (&)[8]>);
    static_assert(!std::is_constructible_v<Input, std::vector<int>> && !std::is_constructible_v<Input, int>);

    // The three ways to read "é" and GS1 data.
    assert(encode(Symbology::Code128, "\xc3\xa9")->text() == "\xc3\xa9");           // one character
    assert(encodeBytes(Symbology::Code128, "\xc3\xa9")->text() == "\xc3\x83\xc2\xa9"); // two
    const auto square = encodeGs1(Symbology::DataMatrix, "[01]09501101530003[10]ABC");
    const auto round = encodeGs1(Symbology::DataMatrix, "(01)09501101530003(10)ABC");
    assert(square && round && *square->svg() == *round->svg());
    assert(*encode(Symbology::DataMatrix, "[01]09501101530003[10]ABC")->svg() != *square->svg());
    assert(encode(Symbology::Gs1_128, "(01)09501101530003")->text() == "(01)09501101530003");
    assert(failsWith(encodeGs1(Symbology::Code128, "[01]09501101530003"), errc::invalid_option, "GS1"));
}

int main()
{
#ifdef _MSC_VER // a failed assert must not open a window
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
    testEverySymbology();
    testLengthLimits();
    testComposites();
    testCheckDigits();
    testWarnings();
    testOptions();
    testHeight();
    testDrawings();
    testStyles();
    testSave();
    testRandom();
    testValue();
    testErrors();
    testInput();
    std::puts("zint tests passed");
}
