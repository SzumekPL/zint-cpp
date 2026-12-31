<p align="center">
  <img width="439" src="docs/logo.svg" alt="zint-cpp: barcodes for modern C++">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17%20%7C%2023-3b82f6?style=flat-square" alt="C++17 and C++23">
  <img src="https://img.shields.io/badge/zint-2.16.0-2dd4bf?style=flat-square" alt="zint 2.16.0">
  <img src="https://img.shields.io/badge/wrapper-one%20header-0ea5e9?style=flat-square" alt="the wrapper is one header">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-3fb950?style=flat-square" alt="MIT license"></a>
</p>

<p align="center">
  <a href="#-quick-start">Quick start</a> ·
  <a href="#-api">API</a> ·
  <a href="#-errors">Errors</a> ·
  <a href="#-differences-from-the-c-api">Differences from C</a>
</p>

<h1></h1>

<img align="right" width="50%" src="docs/typed.svg" alt="The same job: 20 lines in C, 5 with zint-cpp">

**The zint you know, without the pain of C.**

A small C++17/C++23 wrapper for [zint](https://github.com/zint/zint) 2.16.0, the C library that makes barcodes: Code 128, EAN/UPC, GS1-128, Code 39, ITF-14, QR, Data Matrix, Aztec, PDF417, DataBar and others, 103 kinds in total.

- **Easy:** text in, SVG, GIF, BMP or pixels out.
- **Safe:** a code is a normal value, and an option for another kind of code is an error.
- **Clear:** errors are values (`std::expected`), or exceptions with `zint::orThrow`.
- **Small:** one header, C++17 or C++23.

<br clear="right">

## 🚀 Quick start

### Step 1. Add it to your project

<details>
<summary><b>As a subfolder</b></summary>
<br>

```cmake
add_subdirectory(zint-cpp)
target_link_libraries(my_app PRIVATE zint_cpp::zint_cpp)
```

</details>

<details>
<summary><b>As an installed package</b></summary>
<br>

First `cmake --install build --prefix <folder>`, then:

```cmake
find_package(zint_cpp CONFIG REQUIRED) # with -DCMAKE_PREFIX_PATH=<folder>
target_link_libraries(my_app PRIVATE zint_cpp::zint_cpp)
```

The install puts `zint.h`, the library and the two C++17 headers in `zint_cpp` subfolders, so it does not overwrite the files of a system zint.

</details>

### Step 2. Use it

```cpp
#include <zint.hpp>
#include <iostream>

int main()
{
    zint::QrOptions qr;
    qr.level = zint::QrOptions::Level::H; // survives damage of about 30% of the code
    const auto code = zint::encode(zint::Symbology::QrCode, "https://example.com", qr);
    if (!code) {
        std::cerr << code.error().message << '\n';
        return 1;
    }
    for (const auto& warning : code->warnings())
        std::cerr << warning.message << '\n';

    if (const auto saved = code->save("code.svg"); !saved) { // or .gif, .bmp
        std::cerr << saved.error().message << '\n';
        return 1;
    }
    std::cout << code->width() << " x " << code->rows() << " modules\n";
}
```

A label with EAN-13 in memory, here with exceptions (`orThrow` throws `std::system_error`):

```cpp
zint::Bitmap label(std::string_view digits)
{
    const zint::Code code = zint::orThrow(zint::encode(zint::Symbology::Ean13, digits)); // a wrong check digit is an error
    zint::Style style;
    style.scale = 3; // a module has 6 pixels
    style.foreground = {0, 0, 128};
    return zint::orThrow(code.bitmap(style)); // width, height and pixels: RGB, 3 bytes per pixel
}
```

## 📖 API

Everything is in the namespace `zint`. `Result<T>` is `std::expected<T, zint::Error>`.

| Function | What it does |
|---|---|
| `encode(symbology, text, options = {})` | encodes UTF-8 text |
| `encodeBytes(symbology, bytes, options = {})` | encodes raw bytes (`std::string`, `std::vector<std::uint8_t>`, `span`...) |
| `encodeGs1(symbology, text, options = {})` | encodes GS1 data, e.g. `"[01]09501101530003[10]ABC"` or the same with `( )` |
| `code.width()`, `rows()`, `at(x, y)`, `rowHeight(y)` | the modules of the code |
| `code.text()` | the text under the code, in UTF-8 |
| `code.warnings()` | what C changed or does not like, although the code was made |
| `code.svg(style = {})` | an SVG file as `std::string` |
| `code.bitmap(style = {})`, `greyBitmap(style = {})` | an RGB bitmap (3 bytes per pixel) or a gray one (1 byte) |
| `code.save(path, style = {})` | writes to `.svg`, `.gif` or `.bmp` |

A `Code` is a value: a copy is cheap, and drawing changes nothing in it, so you can use it from many threads at the same time.

The shared options are in `Options`: `height` (the height in modules) and `eci` (the character set, e.g. 26 for UTF-8). Options for one kind of code have their own type, and options that are not for this code are an error:

| Type | Codes | Fields |
|---|---|---|
| `QrOptions` | QR | `level`, `version`, `mask` |
| `MicroQrOptions`, `RectangularMicroQrOptions` | Micro QR, rMQR | `level`, `version` |
| `DataMatrixOptions` | Data Matrix | `shape` or `size` |
| `AztecOptions` | Aztec | `correction` or `size` |
| `Pdf417Options` | PDF417 | `correction`, `columns`, `rows` |
| `MicroPdf417Options` | MicroPDF417 | `columns` |
| `CodablockOptions` | Codablock-F | `rows`, `columns` |
| `MinRowsOptions` | Code 16K, Code 49 | `minRows` |
| `DataBarStackedOptions` | DataBar Expanded Stacked | `columns` or `maxRows` |
| `CheckDigitOptions` | Code 39, 2 of 5, Codabar, LOGMARS, Code 93, Plessey | `check`: none, hidden, visible |
| `Code11Options`, `MsiPlesseyOptions` | Code 11, MSI Plessey | check digits |
| `CompositeOptions` | all `...Cc` | `linear` (the data of the linear part), `type` |
| `MaxiCodeOptions` | MaxiCode | `postcode`, `country`, `service` or `moreCorrection` |

`Options` can be made from each of them, so you can give them directly. Together with a height: `Options o(qr); o.eci = 26;`.

`Style` says how to draw: `scale`, `quietZone` (on by default), `marginX`, `marginY`, `border`, `borderWidth`, `text`, `embedFont`, `foreground`, `background` (`std::nullopt` is a transparent background, in SVG and GIF), `rotation`.

## 🔤 Letters outside Latin-1 in QR

By default a QR code has Latin-1. When the text has other characters, zint adds the character set (ECI) itself, for Polish it is Latin-2. You then get the warning `errc::uses_eci`, because not every scanner knows ECI. To choose UTF-8:

```cpp
zint::Options utf8;
utf8.eci = 26;
const auto code = zint::encode(zint::Symbology::QrCode, "Zażółć gęślą jaźń", utf8); // without a warning
```

The text must be in UTF-8. In MSVC the literals in your code are in UTF-8 only with the option `/utf-8`. Linear codes, like Code 128, have at most Latin-1: in them `ż` is the error `errc::invalid_data`.

## 🚨 Errors

`Error` has a `code` (`std::error_code`, the values `ZINT_*` as `zint::errc`) and a `message` with the text from zint, e.g. `Error 275: Invalid check digit '8', expecting '7'`.

| Code | When |
|---|---|
| `errc::too_long` | too much data, and in codes with a fixed length also too little |
| `errc::invalid_data` | a wrong character, wrong UTF-8, empty data, a wrong GS1 identifier |
| `errc::invalid_check` | the given check digit is wrong |
| `errc::invalid_option` | an option out of range, for another code, or one that C cannot meet |
| `errc::memory` | no memory or a bitmap over 1 GB |
| `errc::file_access`, `errc::file_write` | the file cannot be opened or written to the end |
| `errc::encoding_problem` | an internal error of zint |

The warnings in `code.warnings()`: `errc::uses_eci`, `errc::noncompliant` (e.g. too low rows in PDF417, a wrong check digit in GS1 data), `errc::text_truncated`. There is no warning about a linear code that is too low, e.g. EAN-13.

C gives one warning at a time. The wrapper only uncovers the one that `uses_eci` hides. So no warning about a wrong check digit in GS1 data does not always mean that it is good: a warning about an ECI given in `Options`, or about EAN-8 with an add-on, can hide it.

## 🔍 Differences from the C API

These differences from C are there on purpose:

<details>
<summary><b>Show all 12 differences</b></summary>
<br>

1. An option that C changes to another one with the warning `ZINT_WARN_INVALID_OPTION` is an error. The same for an option out of range and an option for another code, which C usually ignores silently.
2. C gives one warning, and the one about an added ECI hides others. The wrapper then shows both.
3. An unknown kind of code is an error. C makes Code 128 from it.
4. A height that cannot be met is an error. C takes another one.
5. A scale below 0.1 in SVG and 0.5 in a bitmap (MaxiCode 0.2, DotCode 1) is an error; C raises it. A bitmap with text at a scale below 1 is an error; C skips the text.
6. The margin required by the standard (`quietZone`) is on by default. In C it is off for most codes.
7. A MaxiCode bitmap so small that it loses its shape is the error `noncompliant`. C only warns.
8. A MaxiCode postcode that C would cut, and a linear part over 127 bytes, are errors.
9. A GIF wider or higher than 65535 pixels is an error. C writes a wrong size in the file.
10. `save()` does not create missing folders, and on Windows it writes SVG with LF line ends. C creates folders.
11. A composite code (`...Cc`) in which the 2D part leaves the linear part less than 5 modules of height gives the warning `noncompliant`. C says nothing, and such a code cannot be read. `Options::height` helps.
12. Codablock-F over 5452 bytes is an error at once. C also ends with an error, but uses up to 0.9 MB of stack for it.

</details>

## 🐞 Memory errors in zint 2.16.0

Found in the source and confirmed with AddressSanitizer through the C API alone. The wrapper does not let them happen:

- EAN or UPC with an add-on, at most 3 modules high, without text: the bitmap is too small, and C writes past its end (`raster.c`, `addon_row_adj_si`). The wrapper refuses a bitmap below 4 modules.
- GS1-128 with a length of exactly 256 bytes: C writes a byte past `text[256]` (`common.c`, `z_hrt_conv_gs1_brackets_nochk`), and when drawing a bitmap a byte past a buffer on the stack.
- In a 32-bit program the size of a big bitmap goes over the range of `size_t` before C checks its limit of 1 GB, and C writes past its end (`raster.c`). The wrapper estimates the size first.
- The longest composite GS1-128 has 1153 modules, and a row in C holds 1152: the last one goes to the next row. The wrapper returns `too_long`.
- NaN as `scale` or `height` passes the range checks. The wrapper checks itself.
- `option_3 = 4` in a low Code 16K: C writes before the start of the bitmap. The wrapper does not have this option.
- A negative `text_gap` with a low EAN with an add-on: C writes past the end of the bitmap. The wrapper does not have this option.

## 🔧 For developers

<details>
<summary><b>Build and test</b></summary>
<br>

You need CMake 3.24 or newer, a C++17 compiler (MSVC 2022, GCC, Clang) and Git. CMake downloads zint (git, the release tag from the first `GIT_TAG` in `CMakeLists.txt`) and builds only its library (`backend`) as a static one, without PNG and without the GS1 Syntax Engine. It also downloads two headers that replace missing types in C++17: [tl::expected](https://github.com/TartanLlama/expected) v1.3.1 and [span-lite](https://github.com/martinmoene/span-lite) v0.11.0. C++23 does not use them.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
```

```powershell
cmake --build build --config Release
```

```powershell
ctest --test-dir build -C Release --output-on-failure
```

</details>

<details>
<summary><b>CI</b></summary>
<br>

- **CI** (`.github/workflows/ci.yml`) builds the project and runs the tests on every push to `main` and every PR: GCC and Clang on Ubuntu, MSVC on Windows, in Debug and Release (C++23), GCC in C++17, and GCC with ASan and UBSan (leaks, double free, access outside a buffer, undefined behavior). After the tests it installs the package and builds `test/consumer` with `find_package`, like another project would.
- **Upstream** (`.github/workflows/upstream.yml`) checks every Monday if there is a newer zint release tag. If yes, it updates the first `GIT_TAG`, builds, runs the tests and opens an issue `Upstream <tag>: tests passed/failed` with the result and a ready change for `CMakeLists.txt` (one issue for each release). You can also start it by hand (Actions → Upstream → Run workflow).

</details>

## 🚧 Limits

- No PNG: zint needs libpng for it. [libpng-cpp](https://github.com/SzumekPL/libpng-cpp) can write the RGB bitmap.
- Not supported: EMF, EPS, PCX, TIF, CMYK, dots in place of squares, several ECI segments and split codes (Structured Append).
- The options of Grid Matrix, Han Xin, Code One, Ultracode, DotCode, Channel Code, DAFT, DPD, VIN and PZN7, and the gap of an EAN add-on, are only chosen automatically.
- The text in a bitmap uses the simple font of zint. An SVG without `embedFont` uses a font of the reader (Arimo, Arial or OCRB).
- GS1 data is checked by zint itself, not by the GS1 Syntax Engine: wrong values in known identifiers are often only the warning `noncompliant`.
- `std::string` and `std::vector` with the result can throw `std::bad_alloc`.

## 📄 License

The zint library (`backend`) uses the BSD-3-Clause license and is linked statically here: a program that uses it must include its copyright notice (the text is at the start of `zint.h`). The zint programs use the GPL, and nothing from them is here. The wrapper itself uses the MIT license (file `LICENSE`). The two C++17 headers installed with the package have their own licenses: tl::expected CC0, span-lite Boost Software License 1.0.

---

🤖 AI model used: Claude Opus 5.6 eXtra
