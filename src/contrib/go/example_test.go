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

package gs1encoders_test

import (
	"errors"
	"fmt"
	"log"

	"gs1encoders"
)

// Data that is set in one form can be read back in each of the other forms.
func Example() {
	gs1encoder, err := gs1encoders.New(nil)
	if err != nil {
		log.Fatal(err)
	}
	defer func() { _ = gs1encoder.Close() }()

	if err = gs1encoder.SetAIDataStr("(01)09521234543213(10)ABC123(99)TEST"); err != nil {
		fmt.Println(err)
		return
	}

	fmt.Println(gs1encoder.DataStr())

	dlURI, err := gs1encoder.DLURI("https://example.com")
	if err != nil {
		fmt.Println(err)
		return
	}
	fmt.Println(dlURI)

	if err = gs1encoder.SetIncludeDataTitlesInHRI(true); err != nil {
		fmt.Println(err)
		return
	}
	for _, line := range gs1encoder.HRI() {
		fmt.Println(line)
	}

	// Output:
	// ^010952123454321310ABC123^99TEST
	// https://example.com/01/09521234543213/10/ABC123?99=TEST
	// GTIN (01) 09521234543213
	// BATCH/LOT (10) ABC123
	// INTERNAL (99) TEST
}

// The kind of an error is given by its type, and the AI that failed
// validation by ErrMarkup.
func ExampleGS1Encoder_ErrMarkup() {
	gs1encoder, err := gs1encoders.New(nil)
	if err != nil {
		log.Fatal(err)
	}
	defer func() { _ = gs1encoder.Close() }()

	err = gs1encoder.SetAIDataStr("(01)09521234543214")

	var parameterError gs1encoders.ParameterError
	if errors.As(err, &parameterError) {
		fmt.Println(parameterError)
		fmt.Println(gs1encoder.ErrMarkup())
	}

	// Output:
	// AI (01): The numeric check digit is incorrect.
	// (01)0952123454321|4|
}

// Barcode scan data sets both the symbology and the data.
func ExampleGS1Encoder_SetScanData() {
	gs1encoder, err := gs1encoders.New(nil)
	if err != nil {
		log.Fatal(err)
	}
	defer func() { _ = gs1encoder.Close() }()

	if err = gs1encoder.SetScanData("]d2010952123454321310ABC123\x1d99TEST"); err != nil {
		fmt.Println(err)
		return
	}

	fmt.Println(gs1encoder.Sym())
	if aiDataStr, ok := gs1encoder.AIDataStr(); ok {
		fmt.Println(aiDataStr)
	}

	// Output:
	// DM
	// (01)09521234543213(10)ABC123(99)TEST
}

// The scan data is what a reader would output for a barcode of the selected
// symbology that carries the data.
func ExampleGS1Encoder_ScanData() {
	gs1encoder, err := gs1encoders.New(nil)
	if err != nil {
		log.Fatal(err)
	}
	defer func() { _ = gs1encoder.Close() }()

	if err = gs1encoder.SetDataStr("https://id.gs1.org/01/09521234543213?99=TEST"); err != nil {
		fmt.Println(err)
		return
	}

	if _, err = gs1encoder.ScanData(); err != nil {
		fmt.Println(err)
	}

	if err = gs1encoder.SetSym(gs1encoders.SymbologyQR); err != nil {
		fmt.Println(err)
		return
	}
	scanData, err := gs1encoder.ScanData()
	if err != nil {
		fmt.Println(err)
		return
	}
	fmt.Println(scanData)

	// Output:
	// No symbology selected
	// ]Q1https://id.gs1.org/01/09521234543213?99=TEST
}

// A Syntax Dictionary file may be loaded in place of the embedded AI table.
func ExampleNew_syntaxDictionary() {
	gs1encoder, err := gs1encoders.New(&gs1encoders.InitOptions{
		SyntaxDictionary:       "nonexistent.txt",
		FallbackOnSyndictError: true,
	})
	if err != nil {
		log.Fatal(err)
	}
	defer func() { _ = gs1encoder.Close() }()

	if _, ok := gs1encoder.InitFallbackWarning(); ok {
		fmt.Println("Using the embedded AI table")
	}

	// Output:
	// Using the embedded AI table
}
