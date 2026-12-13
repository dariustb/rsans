//! The song details in an audio file's tags (ID3, Vorbis comments, RIFF INFO
//! and the like), for filling in a project's title, artist and cover.

use lofty::picture::{MimeType, Picture, PictureType};
use lofty::prelude::*;
use lofty::tag::Tag;
use serde::Serialize;
use std::path::{Path, PathBuf};

#[derive(Debug, Default, PartialEq, Serialize)]
pub struct SongTags {
    pub title: Option<String>,
    pub artist: Option<String>,
    /// Where the embedded cover was saved, when it was asked for and there is one
    pub cover: Option<String>,
}

/// The first non-blank value any of the file's tags has, the main tag first
fn first_text<'a>(tags: &'a [&'a Tag], read: impl Fn(&'a Tag) -> Option<std::borrow::Cow<'a, str>>) -> Option<String> {
    tags.iter().filter_map(|tag| read(tag)).map(|text| text.trim().to_owned()).find(|text| !text.is_empty())
}

/// The file extension for a picture's type, for those a cover can be
fn cover_extension(picture: &Picture) -> Option<&'static str> {
    match picture.mime_type()? {
        MimeType::Png => Some("png"),
        MimeType::Jpeg => Some("jpg"),
        MimeType::Bmp => Some("bmp"),
        MimeType::Gif => Some("gif"),
        _ => None,
    }
}

/// The front cover, or failing that the first picture a cover can be
fn cover_picture<'a>(tags: &[&'a Tag]) -> Option<&'a Picture> {
    let usable = || tags.iter().flat_map(|tag| tag.pictures()).filter(|picture| cover_extension(picture).is_some());
    usable().find(|picture| picture.pic_type() == PictureType::CoverFront).or_else(|| usable().next())
}

/// Saves the cover beside the audio as `<song>-cover.<type>`. A file already
/// there with that name is used as it is, rather than replaced.
fn save_cover(audio: &Path, picture: &Picture) -> Option<PathBuf> {
    let stem = audio.file_stem()?.to_str()?;
    let path = audio.with_file_name(format!("{stem}-cover.{}", cover_extension(picture)?));
    if !path.exists() {
        std::fs::write(&path, picture.data()).ok()?;
    }
    Some(path)
}

/// The title and artist in the audio file's tags, and with `with_cover` its
/// embedded cover, saved as an image file. Anything missing is left out.
pub fn read(path: &str, with_cover: bool) -> Result<SongTags, String> {
    let file = lofty::read_from_path(path).map_err(|error| error.to_string())?;
    let primary = file.primary_tag();
    let tags: Vec<&Tag> =
        primary.into_iter().chain(file.tags().iter().filter(|tag| !primary.is_some_and(|main| std::ptr::eq(main, *tag)))).collect();

    let cover = if with_cover { cover_picture(&tags).and_then(|picture| save_cover(Path::new(path), picture)) } else { None };
    Ok(SongTags {
        title: first_text(&tags, |tag| tag.title()),
        artist: first_text(&tags, |tag| tag.artist()),
        cover: cover.and_then(|path| path.to_str().map(str::to_owned)),
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use lofty::config::WriteOptions;
    use lofty::tag::TagType;

    fn temp_folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("rsans-tags-test-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&folder);
        std::fs::create_dir_all(&folder).unwrap();
        folder
    }

    /// A short silent 16-bit mono WAV
    fn write_wav(path: &Path) {
        let samples = 800u32;
        let mut data = Vec::new();
        data.extend(b"RIFF");
        data.extend((36 + samples * 2).to_le_bytes());
        data.extend(b"WAVEfmt ");
        data.extend(16u32.to_le_bytes());
        data.extend(1u16.to_le_bytes()); // PCM
        data.extend(1u16.to_le_bytes()); // Mono
        data.extend(8000u32.to_le_bytes());
        data.extend(16000u32.to_le_bytes());
        data.extend(2u16.to_le_bytes());
        data.extend(16u16.to_le_bytes());
        data.extend(b"data");
        data.extend((samples * 2).to_le_bytes());
        data.extend(vec![0u8; samples as usize * 2]);
        std::fs::write(path, data).unwrap();
    }

    const PNG: &[u8] = b"\x89PNG\r\n\x1a\nnot really a picture";

    fn tagged_wav(folder: &Path, title: &str, artist: &str, picture: Option<&[u8]>) -> PathBuf {
        let path = folder.join("Night Drive.wav");
        write_wav(&path);
        let mut tag = Tag::new(TagType::Id3v2);
        tag.set_title(title.to_owned());
        tag.set_artist(artist.to_owned());
        if let Some(data) = picture {
            tag.push_picture(Picture::unchecked(data.to_vec()).pic_type(PictureType::CoverFront).mime_type(MimeType::Png).build());
        }
        tag.save_to_path(&path, WriteOptions::default()).unwrap();
        path
    }

    #[test]
    fn reads_the_title_artist_and_cover() {
        let folder = temp_folder("all");
        let audio = tagged_wav(&folder, "Night Drive", "The Late Shift", Some(PNG));

        let tags = read(audio.to_str().unwrap(), true).unwrap();

        let cover = folder.join("Night Drive-cover.png");
        assert_eq!(tags.title.as_deref(), Some("Night Drive"));
        assert_eq!(tags.artist.as_deref(), Some("The Late Shift"));
        assert_eq!(tags.cover.as_deref(), cover.to_str());
        assert_eq!(std::fs::read(&cover).unwrap(), PNG);
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn leaves_the_cover_alone_unless_asked() {
        let folder = temp_folder("no-cover");
        let audio = tagged_wav(&folder, "Night Drive", "The Late Shift", Some(PNG));

        let tags = read(audio.to_str().unwrap(), false).unwrap();

        assert_eq!(tags.cover, None);
        assert!(!folder.join("Night Drive-cover.png").exists());
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn uses_a_cover_already_saved_rather_than_replacing_it() {
        let folder = temp_folder("existing");
        let audio = tagged_wav(&folder, "Night Drive", "The Late Shift", Some(PNG));
        let cover = folder.join("Night Drive-cover.png");
        std::fs::write(&cover, b"mine").unwrap();

        let tags = read(audio.to_str().unwrap(), true).unwrap();

        assert_eq!(tags.cover.as_deref(), cover.to_str());
        assert_eq!(std::fs::read(&cover).unwrap(), b"mine");
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn blank_tags_and_untagged_files_give_nothing() {
        let folder = temp_folder("blank");
        let audio = tagged_wav(&folder, "  ", "", None);
        assert_eq!(read(audio.to_str().unwrap(), true).unwrap(), SongTags::default());

        let plain = folder.join("plain.wav");
        write_wav(&plain);
        assert_eq!(read(plain.to_str().unwrap(), true).unwrap(), SongTags::default());
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn a_missing_file_is_an_error() {
        assert!(read("/no/such/song.flac", true).is_err());
    }
}
