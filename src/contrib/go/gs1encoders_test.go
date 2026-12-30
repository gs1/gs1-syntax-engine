/*
 * GS1 Barcode Syntax Engine
 *
 * This is a contributed example that shows how a Go language binding might
 * be developed.
 *
 *
 * @author Copyright (c) 2026 GS1 AISBL.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 *
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

package gs1encoders

import (
	"errors"
	"reflect"
	"runtime"
	"strings"
	"testing"
	"time"
)

func newEncoder(t *testing.T) *GS1Encoder {
	t.Helper()
	e, err := New(nil)
	if err != nil {
		t.Fatalf("New: %v", err)
	}
	t.Cleanup(func() { check(t, e.Close()) })
	return e
}

func check(t *testing.T, err error) {
	t.Helper()
	if err != nil {
		t.Fatalf("unexpected error: %v", err)
	}
}

func equal(t *testing.T, got, want any) {
	t.Helper()
	if !reflect.DeepEqual(got, want) {
		t.Errorf("got %#v, want %#v", got, want)
	}
}

// Asserts that err is of type T and has a message containing substr
func errorAs[T error](t *testing.T, err error, substr string) {
	t.Helper()
	var target T
	if !errors.As(err, &target) {
		t.Errorf("got error %#v, want a %T", err, target)
		return
	}
	if !strings.Contains(target.Error(), substr) {
		t.Errorf("error %q does not contain %q", target, substr)
	}
}

// Uses results that are of no interest
func discard(...any) {}

func aiDataStr(t *testing.T, e *GS1Encoder) string {
	t.Helper()
	s, ok := e.AIDataStr()
	if !ok {
		t.Errorf("AIDataStr: not AI data")
	}
	return s
}

func dlURI(t *testing.T, e *GS1Encoder, stem string) string {
	t.Helper()
	s, err := e.DLURI(stem)
	check(t, err)
	return s
}

func scanData(t *testing.T, e *GS1Encoder) string {
	t.Helper()
	s, err := e.ScanData()
	check(t, err)
	return s
}

func TestSetDLURI(t *testing.T) {
	e := newEncoder(t)

	check(t, e.SetDataStr("https://id.example.org/test/01/12312312312319?99=TESTING123"))

	equal(t, e.DataStr(), "https://id.example.org/test/01/12312312312319?99=TESTING123")
	equal(t, dlURI(t, e, ""), "https://id.gs1.org/01/12312312312319?99=TESTING123")
	equal(t, aiDataStr(t, e), "(01)12312312312319(99)TESTING123")

	check(t, e.SetIncludeDataTitlesInHRI(true))
	equal(t, e.HRI(), []string{"GTIN (01) 12312312312319", "INTERNAL (99) TESTING123"})

	check(t, e.SetSym(SymbologyDM))
	equal(t, e.Sym(), SymbologyDM)
	equal(t, scanData(t, e), "]d1https://id.example.org/test/01/12312312312319?99=TESTING123")
}

func TestSetAIDataStr(t *testing.T) {
	e := newEncoder(t)

	check(t, e.SetAIDataStr("(01)12312312312319(99)TESTING123"))

	equal(t, e.DataStr(), "^011231231231231999TESTING123")
	equal(t, dlURI(t, e, ""), "https://id.gs1.org/01/12312312312319?99=TESTING123")
	equal(t, aiDataStr(t, e), "(01)12312312312319(99)TESTING123")
	equal(t, e.HRI(), []string{"(01) 12312312312319", "(99) TESTING123"})

	check(t, e.SetSym(SymbologyQR))
	equal(t, e.Sym(), SymbologyQR)
	equal(t, scanData(t, e), "]Q3011231231231231999TESTING123")
}

func TestRequisites(t *testing.T) {
	e := newEncoder(t)

	equal(t, e.ValidationEnabled(ValidationRequisiteAIs), true)

	errorAs[ParameterError](t, e.SetDataStr("^0212312312312319"), "not satisfied")

	check(t, e.SetValidationEnabled(ValidationRequisiteAIs, false))
	equal(t, e.ValidationEnabled(ValidationRequisiteAIs), false)
	check(t, e.SetDataStr("^0212312312312319"))

	equal(t, e.DataStr(), "^0212312312312319")
	_, err := e.DLURI("")
	errorAs[DigitalLinkError](t, err, "without a primary key")
	equal(t, aiDataStr(t, e), "(02)12312312312319")
	equal(t, e.HRI(), []string{"(02) 12312312312319"})

	check(t, e.SetSym(SymbologyDataBarExpanded))
	equal(t, e.Sym(), SymbologyDataBarExpanded)
	equal(t, scanData(t, e), "]e00212312312312319")
}

func TestVersion(t *testing.T) {
	if Version() == "" {
		t.Errorf("Version is empty")
	}
}

func TestDefaults(t *testing.T) {
	e := newEncoder(t)

	equal(t, e.Sym(), SymbologyNone)
	equal(t, e.DataStr(), "")
	equal(t, e.AddCheckDigit(), false)
	equal(t, e.PermitUnknownAIs(), false)
	equal(t, e.PermitZeroSuppressedGTINInDLURIs(), false)
	equal(t, e.IncludeDataTitlesInHRI(), false)
	_, ok := e.AIDataStr()
	equal(t, ok, false)
	_, err := e.ScanData()
	errorAs[ScanDataError](t, err, "No symbology selected")
	equal(t, e.HRI(), []string{})
	equal(t, e.DLIgnoredQueryParams(), []string{})
	equal(t, e.ErrMarkup(), "")
	_, ok = e.InitFallbackWarning()
	equal(t, ok, false)
}

func TestBooleanSetters(t *testing.T) {
	e := newEncoder(t)

	for _, p := range []struct {
		name string
		get  func() bool
		set  func(bool) error
	}{
		{"AddCheckDigit", e.AddCheckDigit, e.SetAddCheckDigit},
		{"PermitUnknownAIs", e.PermitUnknownAIs, e.SetPermitUnknownAIs},
		{"PermitZeroSuppressedGTINInDLURIs", e.PermitZeroSuppressedGTINInDLURIs, e.SetPermitZeroSuppressedGTINInDLURIs},
		{"IncludeDataTitlesInHRI", e.IncludeDataTitlesInHRI, e.SetIncludeDataTitlesInHRI},
	} {
		t.Run(p.name, func(t *testing.T) {
			equal(t, p.get(), false)
			check(t, p.set(true))
			equal(t, p.get(), true)
			check(t, p.set(false))
			equal(t, p.get(), false)
		})
	}
}

func TestAddCheckDigit(t *testing.T) {
	e := newEncoder(t)

	check(t, e.SetSym(SymbologyEAN13))
	check(t, e.SetDataStr("211234567890"))
	_, err := e.ScanData()
	errorAs[ScanDataError](t, err, "")

	check(t, e.SetAddCheckDigit(true))
	check(t, e.SetDataStr("211234567890"))
	equal(t, scanData(t, e), "]E02112345678900")
}

func TestPermitUnknownAIs(t *testing.T) {
	e := newEncoder(t)

	errorAs[ParameterError](t, e.SetAIDataStr("(89)ABC"), "Unrecognised AI")

	check(t, e.SetPermitUnknownAIs(true))
	check(t, e.SetAIDataStr("(89)ABC"))
	equal(t, aiDataStr(t, e), "(89)ABC")
}

func TestPermitZeroSuppressedGTINInDLURIs(t *testing.T) {
	e := newEncoder(t)

	errorAs[ParameterError](t, e.SetDataStr("https://id.gs1.org/01/12345670"), "too short")

	check(t, e.SetPermitZeroSuppressedGTINInDLURIs(true))
	check(t, e.SetDataStr("https://id.gs1.org/01/12345670"))
	equal(t, aiDataStr(t, e), "(01)00000012345670")
}

func TestValidations(t *testing.T) {
	e := newEncoder(t)

	equal(t, e.ValidationEnabled(ValidationMutexAIs), true)
	equal(t, e.ValidationEnabled(ValidationRequisiteAIs), true)
	equal(t, e.ValidationEnabled(ValidationRepeatedAIs), true)
	equal(t, e.ValidationEnabled(ValidationDigSigSerialKey), true)
	equal(t, e.ValidationEnabled(ValidationUnknownAINotDLAttr), true)

	check(t, e.SetValidationEnabled(ValidationRequisiteAIs, false))
	equal(t, e.ValidationEnabled(ValidationRequisiteAIs), false)
	equal(t, e.ValidationEnabled(ValidationMutexAIs), true)
	equal(t, e.ValidationEnabled(ValidationUnknownAINotDLAttr), true)
	check(t, e.SetValidationEnabled(ValidationRequisiteAIs, true))
	equal(t, e.ValidationEnabled(ValidationRequisiteAIs), true)

	check(t, e.SetValidationEnabled(ValidationUnknownAINotDLAttr, false))
	equal(t, e.ValidationEnabled(ValidationUnknownAINotDLAttr), false)
	equal(t, e.ValidationEnabled(ValidationRequisiteAIs), true)

	errorAs[ParameterError](t, e.SetValidationEnabled(ValidationRepeatedAIs, false), "cannot be amended")

	for _, v := range []Validation{-1, ValidationUnknownAINotDLAttr + 1, 1 << 30} {
		errorAs[ParameterError](t, e.SetValidationEnabled(v, true), "Unknown validation")
		equal(t, e.ValidationEnabled(v), false)
	}
}

func TestSetScanData(t *testing.T) {
	e := newEncoder(t)

	check(t, e.SetScanData("]e0011231231231233310ABC123\x1d99XYZ"))
	equal(t, e.Sym(), SymbologyDataBarExpanded)
	equal(t, e.DataStr(), "^011231231231233310ABC123^99XYZ")
	equal(t, aiDataStr(t, e), "(01)12312312312333(10)ABC123(99)XYZ")

	errorAs[ScanDataError](t, e.SetScanData("]e0011231231231233X"), "")
}

func TestNonAIData(t *testing.T) {
	e := newEncoder(t)

	check(t, e.SetDataStr("TESTING"))
	_, ok := e.AIDataStr()
	equal(t, ok, false)
	_, err := e.ScanData()
	errorAs[ScanDataError](t, err, "No symbology selected")
	equal(t, e.HRI(), []string{})
	equal(t, e.DLIgnoredQueryParams(), []string{})
	_, err = e.DLURI("")
	errorAs[DigitalLinkError](t, err, "without a primary key")
}

func TestDLURIWithStem(t *testing.T) {
	e := newEncoder(t)

	check(t, e.SetAIDataStr("(01)12312312312319"))
	equal(t, dlURI(t, e, "https://example.com"), "https://example.com/01/12312312312319")
	equal(t, dlURI(t, e, ""), "https://id.gs1.org/01/12312312312319")
}

func TestDLIgnoredQueryParams(t *testing.T) {
	e := newEncoder(t)

	check(t, e.SetDataStr("https://a/01/12312312312333/22/TESTING?singleton&99=ABC&compound=XYZ"))
	equal(t, e.DLIgnoredQueryParams(), []string{"singleton", "compound=XYZ"})
	equal(t, e.HRI(), []string{"(01) 12312312312333", "(22) TESTING", "(99) ABC"})
}

func TestErrMarkup(t *testing.T) {
	e := newEncoder(t)

	errorAs[ParameterError](t, e.SetDataStr("^011234567890128399ABC"), "check digit")
	if !strings.Contains(e.ErrMarkup(), "|") {
		t.Errorf("ErrMarkup %q has no markup", e.ErrMarkup())
	}
}

func TestEmbeddedNUL(t *testing.T) {
	e := newEncoder(t)

	errorAs[ParameterError](t, e.SetDataStr("^0112312312312333\x00X"), "NUL")
	errorAs[ParameterError](t, e.SetAIDataStr("(01)12312312312333\x00X"), "NUL")
	errorAs[ScanDataError](t, e.SetScanData("]Q3011231231231233\x00X"), "NUL")
	equal(t, e.DataStr(), "")

	check(t, e.SetAIDataStr("(01)12312312312333"))
	_, err := e.DLURI("https://example.com\x00X")
	errorAs[DigitalLinkError](t, err, "Stem must not contain a NUL")
}

func TestSetSym(t *testing.T) {
	e := newEncoder(t)

	for sym := SymbologyNone; sym <= SymbologyDotCode; sym++ {
		check(t, e.SetSym(sym))
		equal(t, e.Sym(), sym)
	}

	check(t, e.SetSym(SymbologyQR))
	for _, sym := range []Symbology{SymbologyNone - 1, SymbologyDotCode + 1, -1 << 31, 1<<31 - 1} {
		errorAs[ParameterError](t, e.SetSym(sym), "Unknown symbology")
		equal(t, e.Sym(), SymbologyQR)
	}
}

func TestSymbologyString(t *testing.T) {
	for sym, name := range map[Symbology]string{
		SymbologyNone:               "None",
		SymbologyDataBarOmni:        "DataBarOmni",
		SymbologyDataBarTruncated:   "DataBarTruncated",
		SymbologyDataBarStacked:     "DataBarStacked",
		SymbologyDataBarStackedOmni: "DataBarStackedOmni",
		SymbologyDataBarLimited:     "DataBarLimited",
		SymbologyDataBarExpanded:    "DataBarExpanded",
		SymbologyUPCA:               "UPCA",
		SymbologyUPCE:               "UPCE",
		SymbologyEAN13:              "EAN13",
		SymbologyEAN8:               "EAN8",
		SymbologyGS1128CCA:          "GS1128CCA",
		SymbologyGS1128CCC:          "GS1128CCC",
		SymbologyQR:                 "QR",
		SymbologyDM:                 "DM",
		SymbologyDotCode:            "DotCode",
		SymbologyNone - 1:           symbologyUnknown,
		SymbologyDotCode + 1:        symbologyUnknown,
	} {
		equal(t, sym.String(), name)
	}
}

// Each symbology is identified by the scan data that it produces
func TestSymbologyScanData(t *testing.T) {
	e := newEncoder(t)

	for sym, want := range map[Symbology]string{
		SymbologyDataBarOmni:        "]e00112312312312319",
		SymbologyDataBarTruncated:   "]e00112312312312319",
		SymbologyDataBarStacked:     "]e00112312312312319",
		SymbologyDataBarStackedOmni: "]e00112312312312319",
		SymbologyDataBarLimited:     "]e00112312312312319",
		SymbologyDataBarExpanded:    "]e00112312312312319",
		SymbologyGS1128CCA:          "]C10112312312312319",
		SymbologyGS1128CCC:          "]C10112312312312319",
		SymbologyQR:                 "]Q30112312312312319",
		SymbologyDM:                 "]d20112312312312319",
		SymbologyDotCode:            "]J10112312312312319",
	} {
		check(t, e.SetSym(sym))
		check(t, e.SetAIDataStr("(01)12312312312319"))
		equal(t, scanData(t, e), want)
	}
}

func TestUseAfterClose(t *testing.T) {
	e := newEncoder(t)
	check(t, e.Close())
	check(t, e.Close())

	_, ok := e.InitFallbackWarning()
	equal(t, ok, false)

	for name, fn := range map[string]func(){
		"ErrMarkup":                           func() { discard(e.ErrMarkup()) },
		"Sym":                                 func() { discard(e.Sym()) },
		"SetSym":                              func() { discard(e.SetSym(SymbologyQR)) },
		"AddCheckDigit":                       func() { discard(e.AddCheckDigit()) },
		"SetAddCheckDigit":                    func() { discard(e.SetAddCheckDigit(true)) },
		"PermitUnknownAIs":                    func() { discard(e.PermitUnknownAIs()) },
		"SetPermitUnknownAIs":                 func() { discard(e.SetPermitUnknownAIs(true)) },
		"PermitZeroSuppressedGTINInDLURIs":    func() { discard(e.PermitZeroSuppressedGTINInDLURIs()) },
		"SetPermitZeroSuppressedGTINInDLURIs": func() { discard(e.SetPermitZeroSuppressedGTINInDLURIs(true)) },
		"ValidationEnabled":                   func() { discard(e.ValidationEnabled(ValidationRequisiteAIs)) },
		"SetValidationEnabled":                func() { discard(e.SetValidationEnabled(ValidationRequisiteAIs, true)) },
		"IncludeDataTitlesInHRI":              func() { discard(e.IncludeDataTitlesInHRI()) },
		"SetIncludeDataTitlesInHRI":           func() { discard(e.SetIncludeDataTitlesInHRI(true)) },
		"DataStr":                             func() { discard(e.DataStr()) },
		"SetDataStr":                          func() { discard(e.SetDataStr("^0112312312312333")) },
		"AIDataStr":                           func() { discard(e.AIDataStr()) },
		"SetAIDataStr":                        func() { discard(e.SetAIDataStr("(01)12312312312319")) },
		"ScanData":                            func() { discard(e.ScanData()) },
		"SetScanData":                         func() { discard(e.SetScanData("]Q1https://id.gs1.org/01/12312312312319")) },
		"DLURI":                               func() { discard(e.DLURI("")) },
		"DLIgnoredQueryParams":                func() { discard(e.DLIgnoredQueryParams()) },
		"HRI":                                 func() { discard(e.HRI()) },
	} {
		t.Run(name, func(t *testing.T) {
			defer func() {
				if recover() == nil {
					t.Errorf("no panic on use after Close")
				}
			}()
			fn()
		})
	}
}

func TestNotInitialised(t *testing.T) {
	var nilEncoder *GS1Encoder
	check(t, nilEncoder.Close())

	var zero GS1Encoder
	check(t, zero.Close())

	for name, fn := range map[string]func(){
		"nil":  func() { discard(nilEncoder.Sym()) },
		"zero": func() { discard(zero.Sym()) },
	} {
		t.Run(name, func(t *testing.T) {
			defer func() {
				if recover() != "gs1encoders: GS1Encoder is not initialised or has been closed" {
					t.Errorf("no panic from the guard")
				}
			}()
			fn()
		})
	}
}

const syntaxDictionary = "../../c-lib/gs1-syntax-dictionary.txt"

func TestInitOptions(t *testing.T) {
	e, err := New(&InitOptions{SyntaxDictionary: syntaxDictionary, NoEmbedded: true})
	check(t, err)
	_, ok := e.InitFallbackWarning()
	equal(t, ok, false)
	check(t, e.SetAIDataStr("(01)12312312312319"))
	check(t, e.Close())

	_, err = New(&InitOptions{SyntaxDictionary: "nonexistent.txt"})
	errorAs[GeneralError](t, err, "nonexistent.txt")

	_, err = New(&InitOptions{NoEmbedded: true})
	errorAs[GeneralError](t, err, "")

	_, err = New(&InitOptions{SyntaxDictionary: "nonexistent\x00.txt"})
	errorAs[GeneralError](t, err, "NUL")

	e, err = New(&InitOptions{})
	check(t, err)
	check(t, e.Close())
}

func TestInitFallbackWarning(t *testing.T) {
	e, err := New(&InitOptions{SyntaxDictionary: "nonexistent.txt", FallbackOnSyndictError: true})
	check(t, err)
	warning, ok := e.InitFallbackWarning()
	equal(t, ok, true)
	if !strings.Contains(warning, "nonexistent.txt") {
		t.Errorf("warning %q does not name the file", warning)
	}
	check(t, e.SetAIDataStr("(01)12312312312319"))
	check(t, e.Close())
}

// A leak of the abandoned instances is reported when run with -asan
func TestFinalizer(t *testing.T) {
	for i := 0; i < 100; i++ {
		if _, err := New(nil); err != nil {
			t.Fatal(err)
		}
	}
	for i := 0; i < 3; i++ {
		runtime.GC()
		time.Sleep(10 * time.Millisecond)
	}
}
