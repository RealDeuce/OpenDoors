use super::{failure, milliseconds, sys, text, Session};
use crate::{
    ColorMarkup, ColorWord, Destination, EncodingErrors, Error, FileDisplay, ListingColors, Result,
    SendError,
};
use std::{ffi::CString, path::Path, time::Duration};

fn count(bytes: &[u8]) -> Result<i32> {
    bytes
        .len()
        .try_into()
        .map_err(|_| Error::InvalidParameter("output length"))
}

impl Session {
    pub(crate) fn attribute(&mut self) -> Result<Option<u8>> {
        // SAFETY: Copy the current signed attribute by value.
        self.call(|ptr| unsafe { u8::try_from((*ptr).od_cur_attrib).ok() })
    }

    pub(crate) fn color_name(&mut self, word: ColorWord) -> Result<String> {
        // SAFETY: Fixed, alignment-one array copied by value.
        let name = self.call(|ptr| unsafe { (*ptr).od_color_names[word as usize] })?;
        text::field(&name, false, self.errors)
    }

    pub(crate) fn parse_color(&mut self, description: &str) -> Result<u8> {
        let mut bytes = text::encode(description, self.errors)?;
        if bytes.contains(&0) {
            return Err(Error::InvalidParameter("color description"));
        }
        bytes.push(0);
        // SAFETY: The parser scans a live terminated buffer. Its internal
        // end cursor is only consumed during a nested formatted print.
        self.call(|_| unsafe { sys::od_color_config(bytes.as_mut_ptr().cast()) })
    }

    pub(crate) fn color_markup(&mut self) -> Result<ColorMarkup> {
        let marker = |byte| (byte != 0).then(|| text::character(byte as u8));
        // SAFETY: Copy the scalar marker fields while the session is active.
        self.call(|ptr| unsafe {
            ColorMarkup {
                delimiter: marker((*ptr).od_color_delimiter),
                attribute_prefix: marker((*ptr).od_color_char),
            }
        })
    }

    pub(crate) fn set_color_markup(&mut self, markup: ColorMarkup) -> Result<()> {
        let marker = |ch| match ch {
            None => Ok(0),
            Some('\0') => Err(Error::InvalidParameter("color marker")),
            Some(c) => text::encode_char(c, EncodingErrors::Strict),
        };
        let delimiter = marker(markup.delimiter)?;
        let prefix = marker(markup.attribute_prefix)?;
        // SAFETY: Both non-pointer fields are updated by the sole owner.
        self.call(|ptr| unsafe {
            (*ptr).od_color_delimiter = delimiter as _;
            (*ptr).od_color_char = prefix as _;
        })
    }

    pub(crate) fn print_colored(&mut self, value: &str) -> Result<()> {
        self.write_colored(&text::encode(value, self.errors)?)
    }

    pub(crate) fn write_colored(&mut self, bytes: &[u8]) -> Result<()> {
        count(bytes)?;
        let text = CString::new(bytes).map_err(|_| Error::InvalidParameter("colored text"))?;
        // SAFETY: A fixed format consumes exactly one live C string. Application
        // text is never used as the variadic format, even when it contains %.
        self.command("colored output", || unsafe {
            sys::od_printf(c"%s".as_ptr(), text.as_ptr())
        })
    }

    pub(crate) fn file_display(&mut self) -> Result<FileDisplay> {
        // SAFETY: Snapshot scalar fields by value during exclusive access.
        self.call(|ptr| unsafe {
            FileDisplay {
                page_pausing: (*ptr).od_page_pausing != 0,
                allow_pause: (*ptr).od_list_pause != 0,
                allow_stop: (*ptr).od_list_stop != 0,
                remote_access_codes: (*ptr).od_no_ra_codes == 0,
                simulate_modem: (*ptr).od_emu_simulate_modem != 0,
                colors: ListingColors {
                    title: (*ptr).od_list_title_col,
                    name: (*ptr).od_list_name_col,
                    size: (*ptr).od_list_size_col,
                    offline: (*ptr).od_list_offline_col,
                    comment: (*ptr).od_list_comment_col,
                },
            }
        })
    }

    pub(crate) fn set_file_display(&mut self, display: FileDisplay) -> Result<()> {
        // SAFETY: Each setting is a scalar, writable on the active session.
        self.call(|ptr| unsafe {
            (*ptr).od_page_pausing = display.page_pausing.into();
            (*ptr).od_list_pause = display.allow_pause.into();
            (*ptr).od_list_stop = display.allow_stop.into();
            (*ptr).od_no_ra_codes = (!display.remote_access_codes).into();
            (*ptr).od_emu_simulate_modem = display.simulate_modem.into();
            (*ptr).od_list_title_col = display.colors.title;
            (*ptr).od_list_name_col = display.colors.name;
            (*ptr).od_list_size_col = display.colors.size;
            (*ptr).od_list_offline_col = display.colors.offline;
            (*ptr).od_list_comment_col = display.colors.comment;
        })
    }

    pub(crate) fn send_file_section(&mut self, path: &Path, section: &str) -> Result<()> {
        self.decoder.require_idle()?;
        let mut path = text::path_bytes(path)?.to_vec();
        path.push(0);
        let mut section = text::encode(section, self.errors)?;
        if section.len() > 253 || section.contains(&0) {
            return Err(Error::InvalidParameter("section"));
        }
        section.push(0);
        // SAFETY: Both writable strings remain live for synchronous display.
        match self.boolean("display section", || unsafe {
            sys::od_send_file_section(path.as_mut_ptr().cast(), section.as_mut_ptr().cast())
        }) {
            Err(Error::Native { code: 0, .. }) => Err(Error::SectionNotFound),
            result => result,
        }
    }

    pub(crate) fn list_files(&mut self, path: &Path) -> Result<()> {
        self.decoder.require_idle()?;
        let mut path = if path.as_os_str().is_empty() {
            Vec::new()
        } else {
            text::path_bytes(path)?.to_vec()
        };
        if path.len() > 99 {
            return Err(Error::InvalidParameter("listing path"));
        }
        path.push(0);
        // SAFETY: The bounded writable file specification lives through display.
        self.boolean("file listing", || unsafe {
            sys::od_list_files(path.as_mut_ptr().cast())
        })
    }

    pub(crate) fn repeat(&mut self, character: char, count: u8) -> Result<()> {
        let byte = text::encode_char(character, self.errors)?;
        // SAFETY: V6 accepts one display byte and a BYTE count by value.
        self.call(|_| unsafe { sys::od_repeat(byte as _, count) })
    }
    pub(crate) fn supports_color(&mut self) -> Result<bool> {
        // SAFETY: Read-only inquiry within an active session.
        self.call(|_| unsafe { sys::od_supports_color() != 0 })
    }
    pub(crate) fn supports_cursor(&mut self) -> Result<bool> {
        // SAFETY: Read-only inquiry within an active session.
        self.call(|_| unsafe { sys::od_supports_cursor() != 0 })
    }
    pub(crate) fn finish_page(&mut self, page: &mut crate::Pager) -> Result<()> {
        let mut state = sys::tODPager {
            rows: page.rows,
            lines: page.lines,
            after_cr: page.after_cr.into(),
        };
        // SAFETY: The pager is writable for the entire synchronous call.
        if self.call(|_| unsafe { sys::od_finish_page(&mut state) })? == 0 {
            return Err(Error::SessionEnded);
        }
        page.after_cr = false;
        Ok(())
    }

    pub(crate) fn page_chunk(&mut self, page: &mut crate::Pager, bytes: &[u8]) -> Result<usize> {
        let len = count(bytes)?;
        let mut state = sys::tODPager {
            rows: page.rows,
            lines: page.lines,
            after_cr: page.after_cr.into(),
        };
        // SAFETY: The counted slice and writable state live through the call.
        let n =
            self.call(|_| unsafe { sys::od_page_chunk(&mut state, bytes.as_ptr().cast(), len) })?;
        let consumed = usize::try_from(n).map_err(|_| Error::SessionEnded)?;
        page.lines = state.lines;
        page.after_cr = state.after_cr != 0;
        Ok(consumed)
    }

    pub(crate) fn print_batch(&mut self, runs: &[(&str, u8)]) -> Result<()> {
        let len = i32::try_from(runs.len()).map_err(|_| Error::InvalidParameter("batch length"))?;
        let mut bytes = Vec::with_capacity(runs.len());
        let mut batch = Vec::with_capacity(runs.len());
        for &(text, attribute) in runs {
            let data = text::encode(text, self.errors)?;
            batch.push(sys::tODLiteralRun {
                data: data.as_ptr().cast(),
                size: count(&data)?,
                attribute,
            });
            bytes.push(data);
        }
        // SAFETY: Both the descriptors and their encoded buffers outlive this call.
        if self.call(|_| unsafe { sys::od_print_batch(batch.as_ptr(), len) })? == 0 {
            return Err(Error::SessionEnded);
        }
        Ok(())
    }

    pub(crate) fn print_literal(&mut self, value: &str, attribute: u8) -> Result<()> {
        let bytes = text::encode(value, self.errors)?;
        let size = count(&bytes)?;
        // SAFETY: The checked byte slice stays live for the synchronous call.
        self.call(|_| unsafe {
            sys::od_write_literal(bytes.as_ptr().cast(), size, attribute.into())
        })
    }
    pub(crate) fn print(&mut self, value: &str) -> Result<()> {
        self.display(&text::encode(value, self.errors)?, Destination::Both)
    }
    pub(crate) fn display(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        let echo = match to {
            Destination::Both => 1,
            Destination::Remote if self.local()? => {
                return Err(Error::Unsupported("no remote connection"))
            }
            Destination::Remote => 0,
            Destination::Local => return Err(Error::Unsupported("local-only counted display")),
        };
        let size = count(bytes)?;
        // SAFETY: The buffer remains readable for exactly size bytes through the call.
        self.call(|_| unsafe { sys::od_disp(bytes.as_ptr().cast(), size, echo) })
    }
    pub(crate) fn emulate(&mut self, bytes: &[u8], to: Destination) -> Result<()> {
        let echo = match to {
            Destination::Both => 1,
            Destination::Local => 0,
            Destination::Remote => return Err(Error::Unsupported("remote-only emulation")),
        };
        count(bytes)?;
        let stream =
            CString::new(bytes).map_err(|_| Error::InvalidParameter("emulation stream"))?;
        // SAFETY: Native processing stops at the owned terminator and retains no pointer.
        self.call(|_| unsafe { sys::od_disp_emu(stream.as_ptr(), echo) })
    }
    pub(crate) fn send_file(&mut self, path: &Path) -> Result<()> {
        let path =
            CString::new(text::path_bytes(path)?).map_err(|_| Error::InvalidParameter("path"))?;
        // SAFETY: The terminated filename outlives synchronous selection and display.
        self.boolean("display file", || unsafe {
            sys::od_send_file(path.as_ptr())
        })
    }
    pub(crate) fn send<'a>(
        &mut self,
        bytes: &'a [u8],
        to: Destination,
        timeout: Option<Duration>,
    ) -> std::result::Result<(), SendError<'a>> {
        let mut sent = 0;
        let result = (|| {
            if to != Destination::Remote {
                return Err(Error::Unsupported("raw display echo"));
            }
            if self.local()? {
                return Err(Error::Unsupported("no remote connection"));
            }
            let size = count(bytes)?;
            let budget = timeout
                .map(milliseconds)
                .transpose()?
                .unwrap_or(sys::OD_NO_TIMEOUT);
            // SAFETY: The payload and exclusive output slot live through this one
            // synchronous call. Read progress even if shutdown interrupts the send.
            let (status, code) = self.call(|ptr| unsafe {
                (*ptr).od_error = 0;
                let status = sys::od_send(bytes.as_ptr().cast(), size, &mut sent, budget);
                (status, (*ptr).od_error)
            })?;
            match status {
                sys::OD_SEND_OK if sent == size => Ok(()),
                sys::OD_SEND_TIMEOUT => Err(Error::Timeout),
                _ => Err(failure("send", code)),
            }
        })();
        result.map_err(|error| {
            let accepted = usize::try_from(sent).unwrap_or(0).min(bytes.len());
            SendError {
                accepted,
                unsent: &bytes[accepted..],
                error,
            }
        })
    }
}
