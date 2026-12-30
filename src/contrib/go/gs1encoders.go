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

// Package gs1encoders is a Go binding for the GS1 Barcode Syntax Engine
// native C library.
//
// A GS1Encoder holds data that is set in one form, such as a bracketed AI
// element string, barcode scan data or a GS1 Digital Link URI, and that can
// then be read back in each of the other forms.
package gs1encoders

/*
#cgo CFLAGS: -I${SRCDIR}/../../c-lib
#cgo LDFLAGS: -L${SRCDIR}/../../c-lib/build -lgs1encoders

#include <stdlib.h>
#include "gs1encoders.h"

// Go memory that holds pointers may not be passed to C, so the options are
// assembled here.
static gs1_encoder* gs1encoders_go_init(const char* const syntaxDictionary, const int flags,
		gs1_encoder_init_status_t* const status, char* const msgBuf, const size_t msgBufSize) {
	gs1_encoder_init_opts_t opts = { 0 };
	opts.struct_size = sizeof(opts);
	opts.flags = (gs1_encoder_init_flags_t)flags;
	opts.status = status;
	opts.msgBuf = msgBuf;
	opts.msgBufSize = msgBufSize;
	opts.syntaxDictionary = syntaxDictionary;
	return gs1_encoder_init_ex(NULL, &opts);
}
*/
import "C"

import (
	"runtime"
	"strings"
	"unsafe"
)

// Symbology is a GS1 barcode symbology.
type Symbology int32

// The symbologies recognised for processing scan data.
const (
	SymbologyNone               Symbology = C.gs1_encoder_sNONE
	SymbologyDataBarOmni        Symbology = C.gs1_encoder_sDataBarOmni
	SymbologyDataBarTruncated   Symbology = C.gs1_encoder_sDataBarTruncated
	SymbologyDataBarStacked     Symbology = C.gs1_encoder_sDataBarStacked
	SymbologyDataBarStackedOmni Symbology = C.gs1_encoder_sDataBarStackedOmni
	SymbologyDataBarLimited     Symbology = C.gs1_encoder_sDataBarLimited
	SymbologyDataBarExpanded    Symbology = C.gs1_encoder_sDataBarExpanded
	SymbologyUPCA               Symbology = C.gs1_encoder_sUPCA
	SymbologyUPCE               Symbology = C.gs1_encoder_sUPCE
	SymbologyEAN13              Symbology = C.gs1_encoder_sEAN13
	SymbologyEAN8               Symbology = C.gs1_encoder_sEAN8
	SymbologyGS1128CCA          Symbology = C.gs1_encoder_sGS1_128_CCA
	SymbologyGS1128CCC          Symbology = C.gs1_encoder_sGS1_128_CCC
	SymbologyQR                 Symbology = C.gs1_encoder_sQR
	SymbologyDM                 Symbology = C.gs1_encoder_sDM
	SymbologyDotCode            Symbology = C.gs1_encoder_sDotCode
)

var symbologyNames = [...]string{
	"None",
	"DataBarOmni",
	"DataBarTruncated",
	"DataBarStacked",
	"DataBarStackedOmni",
	"DataBarLimited",
	"DataBarExpanded",
	"UPCA",
	"UPCE",
	"EAN13",
	"EAN8",
	"GS1128CCA",
	"GS1128CCC",
	"QR",
	"DM",
	"DotCode",
}

// The names must cover the symbologies of the native library.
var _ = [1]struct{}{}[len(symbologyNames)-1-C.gs1_encoder_sNUMSYMS]

const symbologyUnknown = "Unknown"

// String returns the name of the symbology.
func (s Symbology) String() string {
	if s < SymbologyNone || s > SymbologyDotCode {
		return symbologyUnknown
	}
	return symbologyNames[s+1]
}

// Validation is a procedure for validating AI data.
type Validation int32

// The procedures for validating AI data.
const (
	ValidationMutexAIs           Validation = C.gs1_encoder_vMUTEX_AIS
	ValidationRequisiteAIs       Validation = C.gs1_encoder_vREQUISITE_AIS
	ValidationRepeatedAIs        Validation = C.gs1_encoder_vREPEATED_AIS
	ValidationDigSigSerialKey    Validation = C.gs1_encoder_vDIGSIG_SERIAL_KEY
	ValidationUnknownAINotDLAttr Validation = C.gs1_encoder_vUNKNOWN_AI_NOT_DL_ATTR
)

// The procedures must cover those of the native library.
var _ = [1]struct{}{}[ValidationUnknownAINotDLAttr+1-C.gs1_encoder_vNUMVALIDATIONS]

// GeneralError is returned when the library fails to initialise.
type GeneralError string

func (e GeneralError) Error() string { return string(e) }

// ParameterError is returned when the library rejects a value.
type ParameterError string

func (e ParameterError) Error() string { return string(e) }

// ScanDataError is returned when barcode scan data cannot be processed or
// generated.
type ScanDataError string

func (e ScanDataError) Error() string { return string(e) }

// DigitalLinkError is returned when a GS1 Digital Link URI cannot be
// generated.
type DigitalLinkError string

func (e DigitalLinkError) Error() string { return string(e) }

const (
	errNUL     = "Input must not contain a NUL character"
	errStemNUL = "Stem must not contain a NUL character"
)

// InitOptions are the options for New. Fields may be added in future
// versions.
type InitOptions struct {
	// SyntaxDictionary is the path to a GS1 Syntax Dictionary file. If
	// empty, the embedded AI table is used.
	SyntaxDictionary string

	// FallbackOnSyndictError falls back to the embedded AI table if the
	// Syntax Dictionary cannot be loaded, in which case the reason is
	// given by InitFallbackWarning.
	FallbackOnSyndictError bool

	// NoEmbedded refuses to use the embedded AI table, so that New fails
	// if no other AI table can be loaded.
	NoEmbedded bool
}

// noCopy makes the copylocks check of go vet report a copy of a GS1Encoder.
type noCopy struct{}

func (*noCopy) Lock()   {}
func (*noCopy) Unlock() {}

// GS1Encoder is an instance of the GS1 Barcode Syntax Engine.
//
// The library is thread-safe provided that each goroutine operates on its
// own GS1Encoder instance. This applies also to the getters, which mutate
// internal buffers of the native context.
//
// A GS1Encoder must not be copied, since each copy would refer to the same
// instance of the native library. Methods other than Close and
// InitFallbackWarning panic if called after the GS1Encoder is closed.
type GS1Encoder struct {
	_ noCopy

	ctx                 *C.gs1_encoder
	initFallback        bool
	initFallbackWarning string
}

// New creates a GS1Encoder, which should be released by calling Close. A nil
// opts selects the defaults.
//
// It returns a GeneralError if the library fails to initialise.
func New(opts *InitOptions) (*GS1Encoder, error) {
	var syntaxDictionary *C.char
	var flags C.int
	if opts != nil {
		if opts.SyntaxDictionary != "" {
			if syntaxDictionary = cString(opts.SyntaxDictionary); syntaxDictionary == nil {
				return nil, GeneralError(errNUL)
			}
			defer C.free(unsafe.Pointer(syntaxDictionary))
		}
		if opts.FallbackOnSyndictError {
			flags |= C.gs1_encoder_iFALLBACK_ON_SYNDICT_ERROR
		}
		if opts.NoEmbedded {
			flags |= C.gs1_encoder_iNO_EMBEDDED
		}
	}

	var msgBuf [256]C.char
	var status C.gs1_encoder_init_status_t
	ctx := C.gs1encoders_go_init(syntaxDictionary, flags, &status, &msgBuf[0], C.size_t(len(msgBuf)))
	msg := C.GoString(&msgBuf[0])
	if ctx == nil {
		if msg == "" {
			msg = "Failed to initialise the native library"
		}
		return nil, GeneralError(msg)
	}

	e := &GS1Encoder{ctx: ctx}
	if status == C.GS1_ENCODERS_INIT_FALLBACK_TO_EMBEDDED_TABLE {
		e.initFallback = true
		e.initFallbackWarning = msg
	}
	runtime.SetFinalizer(e, func(e *GS1Encoder) { _ = e.Close() })
	return e, nil
}

// Close releases the resources of the native library. It always returns nil
// and may be called repeatedly.
func (e *GS1Encoder) Close() error {
	if e == nil || e.ctx == nil {
		return nil
	}
	C.gs1_encoder_free(e.ctx)
	e.ctx = nil
	runtime.SetFinalizer(e, nil)
	return nil
}

// A closed context must not reach the native library, whose entry points
// require a valid instance.
func (e *GS1Encoder) checkedCtx() *C.gs1_encoder {
	if e == nil || e.ctx == nil {
		panic("gs1encoders: GS1Encoder is not initialised or has been closed")
	}
	return e.ctx
}

// This wrapper returns an error containing the error message whenever an
// error is returned by the native library. Therefore direct access to the
// native error message is not necessary.
func (e *GS1Encoder) errMsg() string {
	return C.GoString(C.gs1_encoder_getErrMsg(e.ctx))
}

// The native library takes NUL-terminated strings, so input containing a NUL
// would be silently truncated. Returns nil for such input.
func cString(s string) *C.char {
	if strings.IndexByte(s, 0) >= 0 {
		return nil
	}
	return C.CString(s)
}

func goStrings(strs **C.char, n C.int) []string {
	out := make([]string, n)
	for i, s := range unsafe.Slice(strs, int(n)) {
		out[i] = C.GoString(s)
	}
	return out
}

// Version returns the version of the native library.
func Version() string {
	return C.GoString(C.gs1_encoder_getVersion())
}

// InitFallbackWarning returns the reason that the Syntax Dictionary could
// not be loaded when New fell back to the embedded AI table. The second
// result is false if there was no fallback. It remains available after the
// GS1Encoder is closed.
func (e *GS1Encoder) InitFallbackWarning() (string, bool) {
	return e.initFallbackWarning, e.initFallback
}

// ErrMarkup returns the AI that failed validation when the most recent error
// was due to invalid AI data, with the offending characters, or otherwise the
// entire AI value, delimited by "|" characters.
//
// It must be read directly after the failed call, since any other call to
// the native library clears it. An error for input that contains a NUL
// character is raised without calling the native library, so does not update
// it.
func (e *GS1Encoder) ErrMarkup() string {
	defer runtime.KeepAlive(e)
	return C.GoString(C.gs1_encoder_getErrMarkup(e.checkedCtx()))
}

// Sym returns the selected symbology.
func (e *GS1Encoder) Sym() Symbology {
	defer runtime.KeepAlive(e)
	return Symbology(C.gs1_encoder_getSym(e.checkedCtx()))
}

// SetSym selects the symbology.
func (e *GS1Encoder) SetSym(sym Symbology) error {
	defer runtime.KeepAlive(e)
	if !C.gs1_encoder_setSym(e.checkedCtx(), C.gs1_encoder_symbologies_t(sym)) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// AddCheckDigit reports whether "add check digit" mode is enabled.
func (e *GS1Encoder) AddCheckDigit() bool {
	defer runtime.KeepAlive(e)
	return bool(C.gs1_encoder_getAddCheckDigit(e.checkedCtx()))
}

// SetAddCheckDigit enables or disables "add check digit" mode for EAN/UPC and
// GS1 DataBar symbols. If disabled, which is the default, the data must
// contain a valid check digit. If enabled, the data must not contain a check
// digit, as one is generated automatically.
func (e *GS1Encoder) SetAddCheckDigit(enabled bool) error {
	defer runtime.KeepAlive(e)
	if !C.gs1_encoder_setAddCheckDigit(e.checkedCtx(), C.bool(enabled)) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// PermitUnknownAIs reports whether AIs that are not in the AI table are
// accepted.
func (e *GS1Encoder) PermitUnknownAIs() bool {
	defer runtime.KeepAlive(e)
	return bool(C.gs1_encoder_getPermitUnknownAIs(e.checkedCtx()))
}

// SetPermitUnknownAIs sets whether AIs that are not in the AI table are
// accepted.
func (e *GS1Encoder) SetPermitUnknownAIs(enabled bool) error {
	defer runtime.KeepAlive(e)
	if !C.gs1_encoder_setPermitUnknownAIs(e.checkedCtx(), C.bool(enabled)) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// PermitZeroSuppressedGTINInDLURIs reports whether a zero-suppressed GTIN is
// accepted in a GS1 Digital Link URI.
func (e *GS1Encoder) PermitZeroSuppressedGTINInDLURIs() bool {
	defer runtime.KeepAlive(e)
	return bool(C.gs1_encoder_getPermitZeroSuppressedGTINinDLuris(e.checkedCtx()))
}

// SetPermitZeroSuppressedGTINInDLURIs sets whether a zero-suppressed GTIN is
// accepted in a GS1 Digital Link URI.
func (e *GS1Encoder) SetPermitZeroSuppressedGTINInDLURIs(enabled bool) error {
	defer runtime.KeepAlive(e)
	if !C.gs1_encoder_setPermitZeroSuppressedGTINinDLuris(e.checkedCtx(), C.bool(enabled)) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// ValidationEnabled reports whether a validation procedure is enabled. It
// returns false for a procedure that is unknown.
func (e *GS1Encoder) ValidationEnabled(validation Validation) bool {
	defer runtime.KeepAlive(e)
	return bool(C.gs1_encoder_getValidationEnabled(e.checkedCtx(), C.gs1_encoder_validations_t(validation)))
}

// SetValidationEnabled enables or disables a validation procedure. It
// returns an error for a procedure that cannot be changed.
func (e *GS1Encoder) SetValidationEnabled(validation Validation, enabled bool) error {
	defer runtime.KeepAlive(e)
	if !C.gs1_encoder_setValidationEnabled(e.checkedCtx(), C.gs1_encoder_validations_t(validation), C.bool(enabled)) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// IncludeDataTitlesInHRI reports whether the HRI includes data titles.
func (e *GS1Encoder) IncludeDataTitlesInHRI() bool {
	defer runtime.KeepAlive(e)
	return bool(C.gs1_encoder_getIncludeDataTitlesInHRI(e.checkedCtx()))
}

// SetIncludeDataTitlesInHRI sets whether the HRI includes data titles.
func (e *GS1Encoder) SetIncludeDataTitlesInHRI(enabled bool) error {
	defer runtime.KeepAlive(e)
	if !C.gs1_encoder_setIncludeDataTitlesInHRI(e.checkedCtx(), C.bool(enabled)) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// DataStr returns the raw data, in which "^" represents FNC1.
func (e *GS1Encoder) DataStr() string {
	defer runtime.KeepAlive(e)
	return C.GoString(C.gs1_encoder_getDataStr(e.checkedCtx()))
}

// SetDataStr sets the raw data, which may be an unbracketed AI element string
// beginning with "^", a GS1 Digital Link URI or plain data.
func (e *GS1Encoder) SetDataStr(data string) error {
	defer runtime.KeepAlive(e)
	ctx := e.checkedCtx()
	cs := cString(data)
	if cs == nil {
		return ParameterError(errNUL)
	}
	defer C.free(unsafe.Pointer(cs))
	if !C.gs1_encoder_setDataStr(ctx, cs) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// AIDataStr returns the data as a bracketed AI element string. The second
// result is false if the data is not AI data.
func (e *GS1Encoder) AIDataStr() (string, bool) {
	defer runtime.KeepAlive(e)
	ret := C.gs1_encoder_getAIdataStr(e.checkedCtx())
	if ret == nil {
		return "", false
	}
	return C.GoString(ret), true
}

// SetAIDataStr sets the data from a bracketed AI element string.
func (e *GS1Encoder) SetAIDataStr(data string) error {
	defer runtime.KeepAlive(e)
	ctx := e.checkedCtx()
	cs := cString(data)
	if cs == nil {
		return ParameterError(errNUL)
	}
	defer C.free(unsafe.Pointer(cs))
	if !C.gs1_encoder_setAIdataStr(ctx, cs) {
		return ParameterError(e.errMsg())
	}
	return nil
}

// ScanData returns the string that a reader would output on scanning a
// barcode of the selected symbology that contains the data.
//
// It returns an error if no symbology is selected or the data cannot be
// carried by the selected symbology.
func (e *GS1Encoder) ScanData() (string, error) {
	defer runtime.KeepAlive(e)
	ret := C.gs1_encoder_getScanData(e.checkedCtx())
	if ret == nil {
		return "", ScanDataError(e.errMsg())
	}
	return C.GoString(ret), nil
}

// SetScanData sets the symbology and the data from the output of a barcode
// reader, which begins with an AIM symbology identifier.
func (e *GS1Encoder) SetScanData(scanData string) error {
	defer runtime.KeepAlive(e)
	ctx := e.checkedCtx()
	cs := cString(scanData)
	if cs == nil {
		return ScanDataError(errNUL)
	}
	defer C.free(unsafe.Pointer(cs))
	if !C.gs1_encoder_setScanData(ctx, cs) {
		return ScanDataError(e.errMsg())
	}
	return nil
}

// DLURI returns a GS1 Digital Link URI for the data. The URI begins with
// stem, or with "https://id.gs1.org" if stem is empty.
//
// It returns an error if the data cannot be represented as a GS1 Digital
// Link URI.
func (e *GS1Encoder) DLURI(stem string) (string, error) {
	defer runtime.KeepAlive(e)
	ctx := e.checkedCtx()
	var cs *C.char
	if stem != "" {
		if cs = cString(stem); cs == nil {
			return "", DigitalLinkError(errStemNUL)
		}
		defer C.free(unsafe.Pointer(cs))
	}
	ret := C.gs1_encoder_getDLuri(ctx, cs)
	if ret == nil {
		return "", DigitalLinkError(e.errMsg())
	}
	return C.GoString(ret), nil
}

// DLIgnoredQueryParams returns the query parameters of a GS1 Digital Link
// URI that were ignored because they are not AIs.
func (e *GS1Encoder) DLIgnoredQueryParams() []string {
	defer runtime.KeepAlive(e)
	var qp **C.char
	out := &qp
	n := C.gs1_encoder_getDLignoredQueryParams(e.checkedCtx(), out)
	return goStrings(qp, n)
}

// HRI returns the Human Readable Interpretation of the AI data, with one
// element for each AI.
func (e *GS1Encoder) HRI() []string {
	defer runtime.KeepAlive(e)
	var hri **C.char
	out := &hri
	n := C.gs1_encoder_getHRI(e.checkedCtx(), out)
	return goStrings(hri, n)
}
