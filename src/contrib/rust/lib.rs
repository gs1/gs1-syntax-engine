/*
 * GS1 Barcode Syntax Engine
 *
 * This is a contributed example that shows how a Rust language binding might
 * be developed.
 *
 *
 * @author Copyright (c) 2021-2026 GS1 AISBL.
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

use std::ffi::{CStr, CString};
use std::fmt;
use std::os::raw::{c_char, c_int};
use std::ptr;

impl TryFrom<c_int> for Symbology {
    type Error = c_int;
    fn try_from(value: c_int) -> Result<Self, Self::Error> {
        match value {
            -1 => Ok(Symbology::None),
            0 => Ok(Symbology::DataBarOmni),
            1 => Ok(Symbology::DataBarTruncated),
            2 => Ok(Symbology::DataBarStacked),
            3 => Ok(Symbology::DataBarStackedOmni),
            4 => Ok(Symbology::DataBarLimited),
            5 => Ok(Symbology::DataBarExpanded),
            6 => Ok(Symbology::UpcA),
            7 => Ok(Symbology::UpcE),
            8 => Ok(Symbology::Ean13),
            9 => Ok(Symbology::Ean8),
            10 => Ok(Symbology::Gs1128Cca),
            11 => Ok(Symbology::Gs1128Ccc),
            12 => Ok(Symbology::Qr),
            13 => Ok(Symbology::Dm),
            14 => Ok(Symbology::DotCode),
            _ => Err(value),
        }
    }
}

#[repr(i32)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Symbology {
    None = -1,
    DataBarOmni = 0,
    DataBarTruncated,
    DataBarStacked,
    DataBarStackedOmni,
    DataBarLimited,
    DataBarExpanded,
    UpcA,
    UpcE,
    Ean13,
    Ean8,
    Gs1128Cca,
    Gs1128Ccc,
    Qr,
    Dm,
    DotCode,
}

#[repr(u32)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Validation {
    MutexAis = 0,
    RequisiteAis,
    RepeatedAis,
    DigSigSerialKey,
    UnknownAiNotDlAttr,
}

#[repr(C)]
struct gs1_encoder {
    _private: [u8; 0],
}

#[repr(C)]
struct gs1_encoder_init_opts {
    struct_size: usize,
    flags: c_int,
    status: *mut c_int,
    msg_buf: *mut c_char,
    msg_buf_size: usize,
    syntax_dictionary: *const c_char,
}

const INIT_NO_EMBEDDED: c_int = 1 << 1;
const INIT_FALLBACK_ON_SYNDICT_ERROR: c_int = 1 << 2;

const INIT_FALLBACK_TO_EMBEDDED_TABLE: c_int = 1;

const MSG_BUF_SIZE: usize = 256;

extern "C" {
    fn gs1_encoder_getVersion() -> *const c_char;
    fn gs1_encoder_init_ex(
        mem: *mut gs1_encoder,
        opts: *const gs1_encoder_init_opts,
    ) -> *mut gs1_encoder;
    fn gs1_encoder_free(ctx: *mut gs1_encoder);
    fn gs1_encoder_getErrMsg(ctx: *mut gs1_encoder) -> *const c_char;
    fn gs1_encoder_getErrMarkup(ctx: *mut gs1_encoder) -> *const c_char;
    fn gs1_encoder_getSym(ctx: *mut gs1_encoder) -> c_int;
    fn gs1_encoder_setSym(ctx: *mut gs1_encoder, sym: c_int) -> bool;
    fn gs1_encoder_getAddCheckDigit(ctx: *mut gs1_encoder) -> bool;
    fn gs1_encoder_setAddCheckDigit(ctx: *mut gs1_encoder, value: bool) -> bool;
    fn gs1_encoder_getPermitUnknownAIs(ctx: *mut gs1_encoder) -> bool;
    fn gs1_encoder_setPermitUnknownAIs(ctx: *mut gs1_encoder, value: bool) -> bool;
    fn gs1_encoder_getPermitZeroSuppressedGTINinDLuris(ctx: *mut gs1_encoder) -> bool;
    fn gs1_encoder_setPermitZeroSuppressedGTINinDLuris(ctx: *mut gs1_encoder, value: bool) -> bool;
    fn gs1_encoder_getValidationEnabled(ctx: *mut gs1_encoder, validation: c_int) -> bool;
    fn gs1_encoder_setValidationEnabled(
        ctx: *mut gs1_encoder,
        validation: c_int,
        enabled: bool,
    ) -> bool;
    fn gs1_encoder_getIncludeDataTitlesInHRI(ctx: *mut gs1_encoder) -> bool;
    fn gs1_encoder_setIncludeDataTitlesInHRI(ctx: *mut gs1_encoder, value: bool) -> bool;
    fn gs1_encoder_getDataStr(ctx: *mut gs1_encoder) -> *const c_char;
    fn gs1_encoder_setDataStr(ctx: *mut gs1_encoder, value: *const c_char) -> bool;
    fn gs1_encoder_getAIdataStr(ctx: *mut gs1_encoder) -> *const c_char;
    fn gs1_encoder_setAIdataStr(ctx: *mut gs1_encoder, value: *const c_char) -> bool;
    fn gs1_encoder_getScanData(ctx: *mut gs1_encoder) -> *const c_char;
    fn gs1_encoder_setScanData(ctx: *mut gs1_encoder, value: *const c_char) -> bool;
    fn gs1_encoder_getDLuri(ctx: *mut gs1_encoder, stem: *const c_char) -> *const c_char;
    fn gs1_encoder_getDLignoredQueryParams(
        ctx: *mut gs1_encoder,
        qp: *mut *mut *mut c_char,
    ) -> c_int;
    fn gs1_encoder_getHRI(ctx: *mut gs1_encoder, hri: *mut *mut *mut c_char) -> c_int;
}

/// Initialisation options for [`GS1Encoder::with_options`].
///
/// Populated via the chained setters. New setters may be added in future
/// versions without breaking existing code.
#[derive(Debug, Clone, Default)]
pub struct InitOptions {
    syntax_dictionary: Option<String>,
    fallback_on_syndict_error: bool,
    no_embedded: bool,
}

impl InitOptions {
    pub fn new() -> Self {
        Self::default()
    }

    /// Path to a GS1 Syntax Dictionary file. If not set, the embedded AI
    /// table is used.
    pub fn syntax_dictionary(mut self, path: &str) -> Self {
        self.syntax_dictionary = Some(path.to_owned());
        self
    }

    /// Fall back to the embedded AI table if the Syntax Dictionary cannot
    /// be loaded.
    pub fn fallback_on_syndict_error(mut self, enabled: bool) -> Self {
        self.fallback_on_syndict_error = enabled;
        self
    }

    /// Refuse to use the embedded AI table. Initialisation fails if no other
    /// AI table can be loaded.
    pub fn no_embedded(mut self, enabled: bool) -> Self {
        self.no_embedded = enabled;
        self
    }
}

pub struct GS1Encoder {
    ctx: *mut gs1_encoder,
    init_fallback_warning: Option<String>,
}

impl GS1Encoder {
    fn get_err_msg(&self) -> String {
        let c_str: &CStr = unsafe { CStr::from_ptr(gs1_encoder_getErrMsg(self.ctx)) };
        c_str.to_str().unwrap().to_owned()
    }

    pub fn new() -> Result<Self, GS1EncoderError> {
        Self::with_options(&InitOptions::default())
    }

    pub fn with_options(options: &InitOptions) -> Result<Self, GS1EncoderError> {
        let syntax_dictionary = options
            .syntax_dictionary
            .as_deref()
            .map(CString::new)
            .transpose()
            .map_err(|_| {
                GS1EncoderError::GS1GeneralError(
                    "Syntax Dictionary path must not contain a NUL character".to_string(),
                )
            })?;

        let mut flags: c_int = 0;
        if options.fallback_on_syndict_error {
            flags |= INIT_FALLBACK_ON_SYNDICT_ERROR;
        }
        if options.no_embedded {
            flags |= INIT_NO_EMBEDDED;
        }

        let mut msg_buf: [c_char; MSG_BUF_SIZE] = [0; MSG_BUF_SIZE];
        let mut status: c_int = 0;
        let opts = gs1_encoder_init_opts {
            struct_size: std::mem::size_of::<gs1_encoder_init_opts>(),
            flags,
            status: &mut status,
            msg_buf: msg_buf.as_mut_ptr(),
            msg_buf_size: MSG_BUF_SIZE,
            syntax_dictionary: syntax_dictionary
                .as_ref()
                .map_or(ptr::null(), |path| path.as_ptr()),
        };

        let ctx = unsafe { gs1_encoder_init_ex(ptr::null_mut(), &opts) };
        let msg = unsafe { CStr::from_ptr(msg_buf.as_ptr()) }
            .to_string_lossy()
            .into_owned();
        if ctx.is_null() {
            return Err(GS1EncoderError::GS1GeneralError(if msg.is_empty() {
                "Failed to initialise the native library".to_string()
            } else {
                msg
            }));
        }

        let init_fallback_warning =
            (status == INIT_FALLBACK_TO_EMBEDDED_TABLE && !msg.is_empty()).then_some(msg);
        Ok(GS1Encoder {
            ctx,
            init_fallback_warning,
        })
    }

    /// The warning message produced when initialisation fell back to the
    /// embedded AI table because the supplied Syntax Dictionary could not be
    /// loaded (only when `fallback_on_syndict_error` was set). `None` on
    /// plain success.
    pub fn get_init_fallback_warning(&self) -> Option<String> {
        self.init_fallback_warning.clone()
    }

    fn release(&mut self) {
        if !self.ctx.is_null() {
            unsafe { gs1_encoder_free(self.ctx) };
            self.ctx = ptr::null_mut();
        }
    }

    /// Consumes the encoder, releasing the native context.
    ///
    /// Taking `self` by value makes use-after-free unrepresentable:
    ///
    /// ```compile_fail
    /// let enc = gs1encoders::GS1Encoder::new().unwrap();
    /// enc.free();
    /// enc.get_version();
    /// ```
    pub fn free(self) {}

    pub fn get_version(&self) -> String {
        let c_str: &CStr = unsafe { CStr::from_ptr(gs1_encoder_getVersion()) };
        c_str.to_str().unwrap().to_owned()
    }

    pub fn get_err_markup(&self) -> String {
        let c_str: &CStr = unsafe { CStr::from_ptr(gs1_encoder_getErrMarkup(self.ctx)) };
        c_str.to_str().unwrap().to_owned()
    }

    pub fn get_sym(&self) -> Symbology {
        let raw = unsafe { gs1_encoder_getSym(self.ctx) };
        Symbology::try_from(raw).expect("Unknown symbology value from native library")
    }

    pub fn set_sym(&mut self, sym: Symbology) -> Result<(), GS1EncoderError> {
        let ret = unsafe { gs1_encoder_setSym(self.ctx, sym as c_int) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_add_check_digit(&self) -> bool {
        unsafe { gs1_encoder_getAddCheckDigit(self.ctx) }
    }

    pub fn set_add_check_digit(&mut self, value: bool) -> Result<(), GS1EncoderError> {
        let ret = unsafe { gs1_encoder_setAddCheckDigit(self.ctx, value) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_permit_unknown_ais(&self) -> bool {
        unsafe { gs1_encoder_getPermitUnknownAIs(self.ctx) }
    }

    pub fn set_permit_unknown_ais(&mut self, value: bool) -> Result<(), GS1EncoderError> {
        let ret = unsafe { gs1_encoder_setPermitUnknownAIs(self.ctx, value) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_permit_zero_suppressed_gtin_in_dl_uris(&self) -> bool {
        unsafe { gs1_encoder_getPermitZeroSuppressedGTINinDLuris(self.ctx) }
    }

    pub fn set_permit_zero_suppressed_gtin_in_dl_uris(
        &mut self,
        value: bool,
    ) -> Result<(), GS1EncoderError> {
        let ret = unsafe { gs1_encoder_setPermitZeroSuppressedGTINinDLuris(self.ctx, value) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_validation_enabled(&self, validation: Validation) -> bool {
        unsafe { gs1_encoder_getValidationEnabled(self.ctx, validation as c_int) }
    }

    pub fn set_validation_enabled(
        &mut self,
        validation: Validation,
        enabled: bool,
    ) -> Result<(), GS1EncoderError> {
        let ret =
            unsafe { gs1_encoder_setValidationEnabled(self.ctx, validation as c_int, enabled) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    #[deprecated(note = "Use get_validation_enabled(Validation::RequisiteAis) instead")]
    pub fn get_validate_ai_associations(&self) -> bool {
        self.get_validation_enabled(Validation::RequisiteAis)
    }

    #[deprecated(note = "Use set_validation_enabled(Validation::RequisiteAis, value) instead")]
    pub fn set_validate_ai_associations(&mut self, value: bool) -> Result<(), GS1EncoderError> {
        self.set_validation_enabled(Validation::RequisiteAis, value)
    }

    pub fn set_include_data_titles_in_hri(&mut self, value: bool) -> Result<(), GS1EncoderError> {
        let ret = unsafe { gs1_encoder_setIncludeDataTitlesInHRI(self.ctx, value) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_include_data_titles_in_hri(&self) -> bool {
        unsafe { gs1_encoder_getIncludeDataTitlesInHRI(self.ctx) }
    }

    pub fn get_data_str(&self) -> String {
        let c_str: &CStr = unsafe { CStr::from_ptr(gs1_encoder_getDataStr(self.ctx)) };
        c_str.to_str().unwrap().to_owned()
    }

    pub fn set_data_str(&mut self, value: &str) -> Result<(), GS1EncoderError> {
        let c_str = CString::new(value).map_err(|_| {
            GS1EncoderError::GS1ParameterError("Input must not contain a NUL character".to_string())
        })?;
        let ret = unsafe { gs1_encoder_setDataStr(self.ctx, c_str.as_ptr() as *const c_char) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_ai_data_str(&self) -> Option<String> {
        let ptr = unsafe { gs1_encoder_getAIdataStr(self.ctx) };
        if ptr.is_null() {
            return None;
        }
        let c_str: &CStr = unsafe { CStr::from_ptr(ptr) };
        Some(c_str.to_str().unwrap().to_owned())
    }

    pub fn set_ai_data_str(&mut self, value: &str) -> Result<(), GS1EncoderError> {
        let c_str = CString::new(value).map_err(|_| {
            GS1EncoderError::GS1ParameterError("Input must not contain a NUL character".to_string())
        })?;
        let ret = unsafe { gs1_encoder_setAIdataStr(self.ctx, c_str.as_ptr() as *const c_char) };
        if !ret {
            return Err(GS1EncoderError::GS1ParameterError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_scan_data(&self) -> Result<String, GS1EncoderError> {
        let ptr = unsafe { gs1_encoder_getScanData(self.ctx) };
        if ptr.is_null() {
            return Err(GS1EncoderError::GS1ScanDataError(self.get_err_msg()));
        }
        let c_str: &CStr = unsafe { CStr::from_ptr(ptr) };
        Ok(c_str.to_str().unwrap().to_owned())
    }

    pub fn set_scan_data(&mut self, value: &str) -> Result<(), GS1EncoderError> {
        let c_str = CString::new(value).map_err(|_| {
            GS1EncoderError::GS1ScanDataError("Input must not contain a NUL character".to_string())
        })?;
        let ret = unsafe { gs1_encoder_setScanData(self.ctx, c_str.as_ptr() as *const c_char) };
        if !ret {
            return Err(GS1EncoderError::GS1ScanDataError(self.get_err_msg()));
        }
        Ok(())
    }

    pub fn get_dl_uri(&self, stem: Option<&str>) -> Result<String, GS1EncoderError> {
        let c_stem = stem
            .map(|s| {
                CString::new(s).map_err(|_| {
                    GS1EncoderError::GS1DigitalLinkError(
                        "Stem must not contain a NUL character".to_string(),
                    )
                })
            })
            .transpose()?;
        let stem_ptr = c_stem
            .as_ref()
            .map_or(ptr::null(), |s| s.as_ptr() as *const c_char);
        let ptr = unsafe { gs1_encoder_getDLuri(self.ctx, stem_ptr) };
        if ptr.is_null() {
            return Err(GS1EncoderError::GS1DigitalLinkError(self.get_err_msg()));
        }
        let c_str: &CStr = unsafe { CStr::from_ptr(ptr) };
        Ok(c_str.to_str().unwrap().to_owned())
    }

    pub fn get_dl_ignored_query_params(&self) -> Vec<String> {
        let mut lines: *mut *mut c_char = ptr::null_mut();
        let size = unsafe { gs1_encoder_getDLignoredQueryParams(self.ctx, &mut lines) };
        let mut params = Vec::with_capacity(size as usize);
        for i in 0..size {
            let c_str: &CStr = unsafe { CStr::from_ptr(*lines.offset(i as isize)) };
            params.push(c_str.to_str().unwrap().to_owned());
        }
        params
    }

    pub fn get_hri(&self) -> Vec<String> {
        let mut lines: *mut *mut c_char = ptr::null_mut();
        let size = unsafe { gs1_encoder_getHRI(self.ctx, &mut lines) };
        let mut hri = Vec::with_capacity(size as usize);
        for i in 0..size {
            let c_str: &CStr = unsafe { CStr::from_ptr(*lines.offset(i as isize)) };
            hri.push(c_str.to_str().unwrap().to_owned());
        }
        hri
    }
}

impl Drop for GS1Encoder {
    fn drop(&mut self) {
        self.release();
    }
}

#[derive(Debug)]
pub enum GS1EncoderError {
    GS1GeneralError(String),
    GS1ParameterError(String),
    GS1ScanDataError(String),
    GS1DigitalLinkError(String),
}

impl fmt::Display for GS1EncoderError {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        match self {
            GS1EncoderError::GS1GeneralError(msg) => write!(f, "{}", msg),
            GS1EncoderError::GS1ParameterError(msg) => write!(f, "{}", msg),
            GS1EncoderError::GS1ScanDataError(msg) => write!(f, "{}", msg),
            GS1EncoderError::GS1DigitalLinkError(msg) => write!(f, "{}", msg),
        }
    }
}

impl std::error::Error for GS1EncoderError {}

#[cfg(test)]
mod tests {
    use super::*;

    const SYNTAX_DICTIONARY: &str = "gs1-syntax-dictionary.txt";

    #[test]
    fn test_set_dl_uri() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        gs1encoder
            .set_data_str("https://id.example.org/test/01/12312312312319?99=TESTING123")
            .unwrap();

        assert_eq!(
            gs1encoder.get_data_str(),
            "https://id.example.org/test/01/12312312312319?99=TESTING123"
        );
        assert_eq!(
            gs1encoder.get_dl_uri(None).unwrap(),
            "https://id.gs1.org/01/12312312312319?99=TESTING123"
        );
        assert_eq!(
            gs1encoder.get_ai_data_str().unwrap(),
            "(01)12312312312319(99)TESTING123"
        );

        gs1encoder.set_include_data_titles_in_hri(true).unwrap();
        assert_eq!(
            gs1encoder.get_hri(),
            vec!["GTIN (01) 12312312312319", "INTERNAL (99) TESTING123"]
        );

        gs1encoder.set_sym(Symbology::Dm).unwrap();
        assert_eq!(gs1encoder.get_sym(), Symbology::Dm);
        assert_eq!(
            gs1encoder.get_scan_data().unwrap(),
            "]d1https://id.example.org/test/01/12312312312319?99=TESTING123"
        );
    }

    #[test]
    fn test_set_ai_data_str() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        gs1encoder
            .set_ai_data_str("(01)12312312312319(99)TESTING123")
            .unwrap();

        assert_eq!(gs1encoder.get_data_str(), "^011231231231231999TESTING123");
        assert_eq!(
            gs1encoder.get_dl_uri(None).unwrap(),
            "https://id.gs1.org/01/12312312312319?99=TESTING123"
        );
        assert_eq!(
            gs1encoder.get_ai_data_str().unwrap(),
            "(01)12312312312319(99)TESTING123"
        );
        assert_eq!(
            gs1encoder.get_hri(),
            vec!["(01) 12312312312319", "(99) TESTING123"]
        );

        gs1encoder.set_sym(Symbology::Qr).unwrap();
        assert_eq!(gs1encoder.get_sym(), Symbology::Qr);
        assert_eq!(
            gs1encoder.get_scan_data().unwrap(),
            "]Q3011231231231231999TESTING123"
        );
    }

    #[test]
    fn test_requisites() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        assert!(gs1encoder.get_validation_enabled(Validation::RequisiteAis));

        let err = gs1encoder.set_data_str("^0212312312312319").unwrap_err();
        assert!(matches!(err, GS1EncoderError::GS1ParameterError(_)));
        assert!(
            err.to_string().contains("not satisfied"),
            "Expected 'not satisfied' in error: {err}"
        );

        gs1encoder
            .set_validation_enabled(Validation::RequisiteAis, false)
            .unwrap();
        assert!(!gs1encoder.get_validation_enabled(Validation::RequisiteAis));
        gs1encoder.set_data_str("^0212312312312319").unwrap();

        assert_eq!(gs1encoder.get_data_str(), "^0212312312312319");
        let err = gs1encoder.get_dl_uri(None).unwrap_err();
        assert!(matches!(err, GS1EncoderError::GS1DigitalLinkError(_)));
        assert!(
            err.to_string().contains("without a primary key"),
            "Expected 'without a primary key' in error: {err}"
        );
        assert_eq!(gs1encoder.get_ai_data_str().unwrap(), "(02)12312312312319");
        assert_eq!(gs1encoder.get_hri(), vec!["(02) 12312312312319"]);

        gs1encoder.set_sym(Symbology::DataBarExpanded).unwrap();
        assert_eq!(gs1encoder.get_sym(), Symbology::DataBarExpanded);
        assert_eq!(gs1encoder.get_scan_data().unwrap(), "]e00212312312312319");
    }

    #[test]
    fn test_version() {
        let gs1encoder = GS1Encoder::new().unwrap();

        let version = gs1encoder.get_version();
        assert!(!version.is_empty());
    }

    #[test]
    fn test_defaults() {
        let gs1encoder = GS1Encoder::new().unwrap();

        assert_eq!(gs1encoder.get_sym(), Symbology::None);
        assert_eq!(gs1encoder.get_data_str(), "");
        assert!(!gs1encoder.get_add_check_digit());
        assert!(!gs1encoder.get_permit_unknown_ais());
        assert!(!gs1encoder.get_permit_zero_suppressed_gtin_in_dl_uris());
        assert!(!gs1encoder.get_include_data_titles_in_hri());
        assert!(gs1encoder.get_ai_data_str().is_none());
        match gs1encoder.get_scan_data() {
            Err(GS1EncoderError::GS1ScanDataError(msg)) => {
                assert!(msg.contains("No symbology selected"))
            }
            other => panic!("expected GS1ScanDataError, got {:?}", other),
        }
        assert!(gs1encoder.get_hri().is_empty());
        assert!(gs1encoder.get_dl_ignored_query_params().is_empty());
        assert_eq!(gs1encoder.get_err_markup(), "");
    }

    #[test]
    fn test_boolean_setters() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        assert!(!gs1encoder.get_add_check_digit());
        gs1encoder.set_add_check_digit(true).unwrap();
        assert!(gs1encoder.get_add_check_digit());
        gs1encoder.set_add_check_digit(false).unwrap();
        assert!(!gs1encoder.get_add_check_digit());

        assert!(!gs1encoder.get_permit_unknown_ais());
        gs1encoder.set_permit_unknown_ais(true).unwrap();
        assert!(gs1encoder.get_permit_unknown_ais());
        gs1encoder.set_permit_unknown_ais(false).unwrap();
        assert!(!gs1encoder.get_permit_unknown_ais());

        assert!(!gs1encoder.get_permit_zero_suppressed_gtin_in_dl_uris());
        gs1encoder
            .set_permit_zero_suppressed_gtin_in_dl_uris(true)
            .unwrap();
        assert!(gs1encoder.get_permit_zero_suppressed_gtin_in_dl_uris());
        gs1encoder
            .set_permit_zero_suppressed_gtin_in_dl_uris(false)
            .unwrap();
        assert!(!gs1encoder.get_permit_zero_suppressed_gtin_in_dl_uris());

        assert!(!gs1encoder.get_include_data_titles_in_hri());
        gs1encoder.set_include_data_titles_in_hri(true).unwrap();
        assert!(gs1encoder.get_include_data_titles_in_hri());
        gs1encoder.set_include_data_titles_in_hri(false).unwrap();
        assert!(!gs1encoder.get_include_data_titles_in_hri());
    }

    #[test]
    fn test_validations() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        assert!(gs1encoder.get_validation_enabled(Validation::MutexAis));
        assert!(gs1encoder.get_validation_enabled(Validation::RequisiteAis));
        assert!(gs1encoder.get_validation_enabled(Validation::RepeatedAis));
        assert!(gs1encoder.get_validation_enabled(Validation::DigSigSerialKey));
        assert!(gs1encoder.get_validation_enabled(Validation::UnknownAiNotDlAttr));

        gs1encoder
            .set_validation_enabled(Validation::RequisiteAis, false)
            .unwrap();
        assert!(!gs1encoder.get_validation_enabled(Validation::RequisiteAis));
        gs1encoder
            .set_validation_enabled(Validation::RequisiteAis, true)
            .unwrap();
        assert!(gs1encoder.get_validation_enabled(Validation::RequisiteAis));

        let err = gs1encoder
            .set_validation_enabled(Validation::RepeatedAis, false)
            .unwrap_err();
        assert!(matches!(err, GS1EncoderError::GS1ParameterError(_)));
    }

    #[test]
    fn test_set_scan_data() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        gs1encoder
            .set_scan_data("]e0011231231231233310ABC123\x1D99XYZ")
            .unwrap();
        assert_eq!(gs1encoder.get_sym(), Symbology::DataBarExpanded);
        assert_eq!(gs1encoder.get_data_str(), "^011231231231233310ABC123^99XYZ");
        assert_eq!(
            gs1encoder.get_ai_data_str().unwrap(),
            "(01)12312312312333(10)ABC123(99)XYZ"
        );
    }

    #[test]
    fn test_non_ai_data() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        gs1encoder.set_data_str("TESTING").unwrap();
        assert!(gs1encoder.get_ai_data_str().is_none());
        match gs1encoder.get_scan_data() {
            Err(GS1EncoderError::GS1ScanDataError(msg)) => {
                assert!(msg.contains("No symbology selected"))
            }
            other => panic!("expected GS1ScanDataError, got {:?}", other),
        }
        assert!(gs1encoder.get_hri().is_empty());
        assert!(gs1encoder.get_dl_ignored_query_params().is_empty());
        let err = gs1encoder.get_dl_uri(None).unwrap_err();
        assert!(matches!(err, GS1EncoderError::GS1DigitalLinkError(_)));
        assert!(
            err.to_string().contains("without a primary key"),
            "Expected 'without a primary key' in error: {err}"
        );
    }

    #[test]
    fn test_get_dl_uri_with_stem() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        gs1encoder.set_ai_data_str("(01)12312312312319").unwrap();
        let custom_uri = gs1encoder.get_dl_uri(Some("https://example.com")).unwrap();
        assert!(
            custom_uri.starts_with("https://example.com/"),
            "Expected custom stem in URI: {custom_uri}"
        );
        let default_uri = gs1encoder.get_dl_uri(None).unwrap();
        assert!(
            default_uri.starts_with("https://id.gs1.org/"),
            "Expected default stem in URI: {default_uri}"
        );
    }

    #[test]
    fn test_dl_ignored_query_params() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        gs1encoder
            .set_data_str("https://a/01/12312312312333/22/TESTING?singleton&99=ABC&compound=XYZ")
            .unwrap();
        assert_eq!(
            gs1encoder.get_dl_ignored_query_params(),
            vec!["singleton", "compound=XYZ"]
        );
        assert_eq!(
            gs1encoder.get_hri(),
            vec!["(01) 12312312312333", "(22) TESTING", "(99) ABC"]
        );
    }

    #[test]
    fn test_err_markup() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        let err = gs1encoder
            .set_data_str("^011234567890128399ABC")
            .unwrap_err();
        assert!(matches!(err, GS1EncoderError::GS1ParameterError(_)));
        assert!(
            err.to_string().contains("check digit"),
            "Expected 'check digit' in error: {err}"
        );
        assert!(!gs1encoder.get_err_markup().is_empty());
        assert!(
            gs1encoder.get_err_markup().contains('|'),
            "Error markup should contain '|' delimiters: {}",
            gs1encoder.get_err_markup()
        );
    }

    #[test]
    fn test_syntax_dictionary_path() {
        let mut gs1encoder =
            GS1Encoder::with_options(&InitOptions::new().syntax_dictionary(SYNTAX_DICTIONARY))
                .unwrap();
        assert!(gs1encoder.get_init_fallback_warning().is_none());
        gs1encoder.set_ai_data_str("(01)12312312312333").unwrap();
        assert_eq!(gs1encoder.get_ai_data_str().unwrap(), "(01)12312312312333");
    }

    #[test]
    fn test_bad_syntax_dictionary_path() {
        match GS1Encoder::with_options(
            &InitOptions::new().syntax_dictionary("nonexistent-file.txt"),
        ) {
            Err(GS1EncoderError::GS1GeneralError(msg)) => assert!(
                msg.contains("nonexistent-file.txt"),
                "Error message should contain the filename: {}",
                msg
            ),
            _ => panic!("Expected GS1GeneralError"),
        }
    }

    #[test]
    fn test_fallback_on_syndict_error() {
        let mut gs1encoder = GS1Encoder::with_options(
            &InitOptions::new()
                .syntax_dictionary("nonexistent-file.txt")
                .fallback_on_syndict_error(true),
        )
        .unwrap();
        gs1encoder.set_ai_data_str("(01)12312312312333").unwrap();
        assert_eq!(gs1encoder.get_ai_data_str().unwrap(), "(01)12312312312333");
        let warning = gs1encoder.get_init_fallback_warning().unwrap();
        assert!(warning.contains("nonexistent-file.txt"));
    }

    #[test]
    fn test_init_fallback_warning_none_on_plain_success() {
        let gs1encoder = GS1Encoder::new().unwrap();
        assert!(gs1encoder.get_init_fallback_warning().is_none());
    }

    #[test]
    fn test_no_embedded() {
        assert!(matches!(
            GS1Encoder::with_options(&InitOptions::new().no_embedded(true)),
            Err(GS1EncoderError::GS1GeneralError(_))
        ));
    }

    #[test]
    fn test_syntax_dictionary_path_interior_nul_is_error() {
        assert!(matches!(
            GS1Encoder::with_options(&InitOptions::new().syntax_dictionary("bad\0path")),
            Err(GS1EncoderError::GS1GeneralError(_))
        ));
    }

    #[test]
    fn test_drop() {
        let gs1encoder = GS1Encoder::new().unwrap();
        assert!(!gs1encoder.get_version().is_empty());
        drop(gs1encoder); // Should trigger Drop and free native resources
    }

    #[test]
    fn test_free_consumes() {
        let gs1encoder = GS1Encoder::new().unwrap();
        gs1encoder.free(); // Moves the encoder; use afterwards is a compile error
    }

    #[test]
    fn test_interior_nul_is_error() {
        let mut gs1encoder = GS1Encoder::new().unwrap();

        assert!(matches!(
            gs1encoder.set_data_str("bad\0data"),
            Err(GS1EncoderError::GS1ParameterError(_))
        ));
        assert!(matches!(
            gs1encoder.set_ai_data_str("bad\0data"),
            Err(GS1EncoderError::GS1ParameterError(_))
        ));
        assert!(matches!(
            gs1encoder.set_scan_data("bad\0data"),
            Err(GS1EncoderError::GS1ScanDataError(_))
        ));
        gs1encoder.set_ai_data_str("(01)12312312312319").unwrap();
        assert!(matches!(
            gs1encoder.get_dl_uri(Some("https://bad\0stem")),
            Err(GS1EncoderError::GS1DigitalLinkError(_))
        ));
    }
}
