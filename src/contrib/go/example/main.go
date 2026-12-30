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

package main

import (
	"fmt"
	"log"

	"gs1encoders"
)

func run() error {
	gs1encoder, err := gs1encoders.New(nil)
	if err != nil {
		return err
	}
	defer func() { _ = gs1encoder.Close() }()

	fmt.Printf("\nVersion: %s\n\n", gs1encoders.Version())

	// Set symbology to DataMatrix
	if err = gs1encoder.SetSym(gs1encoders.SymbologyDM); err != nil {
		return err
	}
	fmt.Printf("Symbology: %s\n", gs1encoder.Sym())

	// Demonstrate validation control
	fmt.Printf("RequisiteAIs validation enabled: %t\n",
		gs1encoder.ValidationEnabled(gs1encoders.ValidationRequisiteAIs))
	if err = gs1encoder.SetValidationEnabled(gs1encoders.ValidationRequisiteAIs, false); err != nil {
		return err
	}
	fmt.Printf("RequisiteAIs validation enabled (after disable): %t\n",
		gs1encoder.ValidationEnabled(gs1encoders.ValidationRequisiteAIs))

	// Set AI data
	aiData := "(01)09521234543213(10)ABC123(99)TEST"
	if err = gs1encoder.SetAIDataStr(aiData); err != nil {
		return err
	}
	fmt.Printf("\nAI IN:  %s\n", aiData)
	aiOut, ok := gs1encoder.AIDataStr()
	if !ok {
		aiOut = "Not AI data"
	}
	fmt.Printf("AI OUT: %s\n", aiOut)
	fmt.Printf("DATA:   %s\n", gs1encoder.DataStr())

	// HRI with data titles
	if err = gs1encoder.SetIncludeDataTitlesInHRI(true); err != nil {
		return err
	}
	titleSuffix := ""
	if gs1encoder.IncludeDataTitlesInHRI() {
		titleSuffix = " (including data titles)"
	}
	fmt.Printf("\nHRI%s:\n", titleSuffix)
	for _, h := range gs1encoder.HRI() {
		fmt.Printf("    %s\n", h)
	}

	// DL URI
	if dlURI, dlErr := gs1encoder.DLURI("https://example.com"); dlErr != nil {
		fmt.Printf("\nDL URI: Failed: %v\n", dlErr)
	} else {
		fmt.Printf("\nDL URI: %s\n", dlURI)
	}

	// Scan data round-trip
	if scanData, scanErr := gs1encoder.ScanData(); scanErr != nil {
		fmt.Printf("Scan data: Failed: %v\n", scanErr)
	} else {
		fmt.Printf("Scan data: %s\n", scanData)
	}

	// DL ignored query params
	if ignored := gs1encoder.DLIgnoredQueryParams(); len(ignored) > 0 {
		fmt.Printf("\nIgnored DL query params:\n")
		for _, p := range ignored {
			fmt.Printf("    %s\n", p)
		}
	}

	// Demonstrate boolean properties
	fmt.Printf("\nAdd check digit: %t\n", gs1encoder.AddCheckDigit())
	fmt.Printf("Permit unknown AIs: %t\n", gs1encoder.PermitUnknownAIs())
	fmt.Printf("Permit zero-suppressed GTIN in DL URIs: %t\n",
		gs1encoder.PermitZeroSuppressedGTINInDLURIs())

	return nil
}

func main() {
	if err := run(); err != nil {
		log.Fatal(err)
	}
}
