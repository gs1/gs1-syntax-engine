# GS1 Barcode Syntax Engine

The GS1 Barcode Syntax Engine ("Syntax Engine") supports processing of GS1
syntax data, including Application Identifier element strings and GS1 Digital
Link URIs.

The project is a component of the [GS1 Barcode Syntax
Resource](https://ref.gs1.org/tools/gs1-barcode-syntax-resource/) that serves
as a reference implementation of a framework for processing the
[GS1 Barcode Syntax Dictionary](https://ref.gs1.org/tools/gs1-barcode-syntax-resource/syntax-dictionary/)
and its subordinate
[GS1 Barcode Syntax Tests](https://ref.gs1.org/tools/gs1-barcode-syntax-resource/syntax-tests/).

## What's included

The GS1 Barcode Syntax Engine consists of a native C library, a header-based C++
wrapper, and bindings for C# .NET, Java/Kotlin, Swift, and JavaScript + WebAssembly,
providing idiomatic interfaces to the native library from a variety of
high-level programming languages.

| Language/binding   | Technology          | Platforms                | Package                                                    | Documentation links                                                                                                                                                                                                                                                                                                                                                                            |
|--------------------|---------------------|--------------------------|------------------------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| C                  | Native code         | Cross-platform, embedded | -                                                          | [Overview](https://gs1.github.io/gs1-syntax-engine/), [Quick Start](https://gs1.github.io/gs1-syntax-engine/#quick-start), [Examples](https://gs1.github.io/gs1-syntax-engine/#example-uses), [API reference](https://gs1.github.io/gs1-syntax-engine/gs1encoders_8h.html)                                                                                                                     |
| C++                | Header-based wrapper| Cross-platform, embedded | -                                                          | [Overview](https://gs1.github.io/gs1-syntax-engine/), [Quick Start](https://gs1.github.io/gs1-syntax-engine/#quick-start), [Examples](https://gs1.github.io/gs1-syntax-engine/#example-uses), [API reference](https://gs1.github.io/gs1-syntax-engine/group__cppapi.html)                                                                                                                      |
| C# .NET            | P/Invoke wrapper    | Windows, Linux, macOS    | -                                                          | [Overview](https://gs1.github.io/gs1-syntax-engine/cs/), [Quick Start](https://gs1.github.io/gs1-syntax-engine/cs/#quick-start), [Examples](https://gs1.github.io/gs1-syntax-engine/cs/#example-uses), [API reference](https://gs1.github.io/gs1-syntax-engine/cs/GS1.Encoders.GS1Encoder.html)                                                                                                |
| Java (and Kotlin)  | JNI wrapper         | Cross-platform, Android  | -                                                          | [Overview](https://gs1.github.io/gs1-syntax-engine/java/), [Quick Start](https://gs1.github.io/gs1-syntax-engine/java/org/gs1/gs1encoders/package-summary.html#quick-start), [Examples](https://gs1.github.io/gs1-syntax-engine/java/org/gs1/gs1encoders/package-summary.html#example-uses), [API reference](https://gs1.github.io/gs1-syntax-engine/java/org/gs1/gs1encoders/GS1Encoder.html) |
| Swift (and iOS)    | C interoperability  | macOS, iOS               | [SPI](https://swiftpackageindex.com/gs1/gs1encoders-swift) | [Overview](https://gs1.github.io/gs1-syntax-engine/swift/), [Quick Start](https://gs1.github.io/gs1-syntax-engine/swift/#quick-start), [Examples](https://gs1.github.io/gs1-syntax-engine/swift/#example-uses), [API reference](https://gs1.github.io/gs1-syntax-engine/swift/Classes/GS1Encoder.html)                                                                                         |
| JavaScript         | WebAssembly         | Browser, Node.js         | [npm](https://www.npmjs.com/package/gs1encoder)            | [Overview](https://gs1.github.io/gs1-syntax-engine/js-wasm/), [Quick Start](https://gs1.github.io/gs1-syntax-engine/js-wasm/#quick-start), [Examples](https://gs1.github.io/gs1-syntax-engine/js-wasm/#example-uses), [API reference](https://gs1.github.io/gs1-syntax-engine/js-wasm/GS1encoder.html)                                                                                         |

It is intended to be integrated into a wide variety of
[deployment scenarios](https://github.com/gs1/gs1-syntax-engine/wiki/Deployment-Scenarios).

## Third-party implementations

The following independent projects build on the GS1 Barcode Syntax Dictionary.
They are not maintained, reviewed or endorsed by GS1; refer to each project for
its scope, status and support.

| Language | Project                                       | Description                                                                                                                                                                                                         |
|----------|-----------------------------------------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Go       | [gs1-go](https://github.com/galenzo17/gs1-go) | Parses and validates AI element strings, with a Go translation of the Syntax Dictionary linters tested against the unit tests of this project and of the Syntax Dictionary. Does not process GS1 Digital Link URIs. |

## Example Applications

There is a large corpus of example code.

**C:**

- API usage example ([source](src/c-lib/example.c))

**C++:**

- [Console application](https://github.com/gs1/gs1-syntax-engine/wiki/Console-Application-User-Guide) ([source](src/c-lib/gs1encoders-cpp-app.cpp))

**C# .NET:**

- [Windows WPF desktop application](https://github.com/gs1/gs1-syntax-engine/wiki/Desktop-Application-User-Guide) ([source](src/dotnet-app))

**Java/Kotlin:**

- Console application ([source](src/java/Example.java))
- Android mobile app with ML Kit barcode scanning ([source](src/android))

**Swift:**

- Console application ([source](src/swift/Sources/Example/Example.swift))
- iOS mobile app with ML Kit barcode scanning ([source](src/ios))

**JavaScript/Wasm:**

- Browser-based web application ([source](src/js-wasm/example.html))
- Node.js console application ([source](src/js-wasm/example.node.mjs))
- Node.js HTTP web service with example client ([source](src/js-wasm/example-web-service.node.mjs))

## Pre-built Demos

Pre-built demonstration applications are available for quick evaluation
without needing to build from source. All demos can be
[downloaded from the latest release](https://github.com/gs1/gs1-syntax-engine/releases/latest).

| Application     | Filename                              | Instructions                                                                                                                |
|-----------------|---------------------------------------|-----------------------------------------------------------------------------------------------------------------------------|
| Windows console | `gs1encoders-windows-console-app.zip` | [Console Guide](https://github.com/gs1/gs1-syntax-engine/wiki/Console-Application-User-Guide)                               |
| Linux console   | `gs1encoders-linux-app.zip`           | [Console Guide](https://github.com/gs1/gs1-syntax-engine/wiki/Console-Application-User-Guide)                               |
| Windows desktop | `gs1encoders-windows-gui-app.zip`     | [Desktop Guide](https://github.com/gs1/gs1-syntax-engine/wiki/Desktop-Application-User-Guide)                               |
| Browser app     | `gs1encoders-wasm-app.zip`            | Serve `example.{html+mjs}`, `gs1encoder.mjs`, `gs1encoder-wasm.{mjs+wasm}`; `.wasm` must have MIME type: `application/wasm` |
| Node.js console | `gs1encoders-wasm-app.zip`            | Run `node example.node.mjs`                                                                                                 |
| -               | `gs1encoders-jsonly-app.zip`          | Pure JavaScript (asm.js) alternative to Wasm build; No `.wasm` file                                                         |

**Note:** The Windows pre-built applications require the [Microsoft Visual C++
Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist)
to be installed on the target system.

## Pre-built Library Assets

The library is also provided in the form of a pre-built library for Windows
(portable DLL), along with associated development headers (.h) and linker
(.lib) files available from the
[releases page](https://github.com/gs1/gs1-syntax-engine/releases/latest).

Filename: `gs1encoders-windows-libs.zip`.

The license is permissive allowing for the source code to be vendored into an
application codebase (Open Source or proprietary) or for the pre-built shared
library to be redistributed with an application.

## Source Code

Source code is organised in the following directories:

| Directory                          | Purpose                                                                           |
| ---------------------------------- | --------------------------------------------------------------------------------- |
| [`src/c-lib`](src/c-lib)           | Native C library, unit tests, fuzzers, C example and C++ demo console application |
| [`src/dotnet-lib`](src/dotnet-lib) | C# .NET wrapper source                                                            |
| [`src/dotnet-app`](src/dotnet-app) | Demo C# .NET desktop application (WPF) source                                     |
| [`src/java`](src/java)             | Java wrapper source and demo console application                                  |
| [`src/swift`](src/swift)           | Swift package source with demo console application                                |
| [`src/js-wasm`](src/js-wasm)       | JavaScript wrapper source with demo web and Node.js applications                  |
| [`src/android`](src/android)       | Android Studio project source demonstrating mobile integration                    |
| [`src/ios`](src/ios)               | Xcode project source demonstrating iOS integration                                |
