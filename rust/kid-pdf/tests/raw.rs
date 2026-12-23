//! A deflate stream without a frame, as a ZIP file's entries hold it.

use kid_pdf::inflate_raw;

const PACKED: [u8; 21] = [0xB3, 0x49, 0xB4, 0xCB, 0x48, 0xCD, 0xC9, 0xC9, 0x57, 0x18, 0x25, 0x47, 0xC9, 0xE1, 0x41, 0xDA, 0xE8, 0x27, 0xDA, 0x01, 0x00];

#[test]
fn a_raw_stream_inflates() {
    let text = format!("<a>{}</a>", "hello hello hello ".repeat(40));
    assert_eq!(inflate_raw(&PACKED, 1000), Ok(text.clone().into_bytes()));
    assert_eq!(inflate_raw(&PACKED, text.len()).map(|out| out.len()), Ok(727));
    assert_eq!(inflate_raw(&PACKED, text.len() - 1), Err("it inflates past the size allowed".to_owned()));
}

#[test]
fn a_cut_raw_stream_is_refused() {
    for cut in 0..PACKED.len() - 1 {
        assert!(inflate_raw(&PACKED[..cut], 1000).is_err(), "{cut}");
    }
}
