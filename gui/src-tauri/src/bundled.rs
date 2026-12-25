//! Files installed with the app (copied into `bundled/` by build.rs), and the
//! data folder the app keeps its own files in.

use std::io::Write;
use std::path::{Path, PathBuf};

use tauri::{AppHandle, Manager};

/// Where the app's `bundled/` files were installed
pub fn folder(app: &AppHandle) -> Option<PathBuf> {
    app.path().resource_dir().ok().map(|resources| resources.join("bundled"))
}

/// The whisper.cpp files installed with the app: its model list and download
/// script, laid out like a checkout's
pub fn whisper_dir(app: &AppHandle) -> Option<PathBuf> {
    folder(app).map(|bundled| bundled.join("whisper"))
}

/// Where the app keeps files that belong to this computer:
/// `$XDG_DATA_HOME/rsans`, else `~/.local/share/rsans`
pub fn data_folder() -> Option<PathBuf> {
    let from = |variable: &str| std::env::var_os(variable).filter(|value| !value.is_empty()).map(PathBuf::from);
    from("XDG_DATA_HOME")
        .or_else(|| from("HOME").map(|home| home.join(".local").join("share")))
        .map(|data| data.join("rsans"))
}

fn same_contents(a: &Path, b: &Path) -> bool {
    match (std::fs::metadata(a), std::fs::metadata(b)) {
        (Ok(first), Ok(second)) if first.len() == second.len() => std::fs::read(a).ok() == std::fs::read(b).ok(),
        _ => false,
    }
}

/// Copies `source` to `target` unless it's already there, through a temporary
/// file renamed into place.
fn install(source: &Path, target: &Path) -> std::io::Result<()> {
    if same_contents(source, target) {
        return Ok(());
    }
    if let Some(parent) = target.parent() {
        std::fs::create_dir_all(parent)?;
    }
    let mut temporary = target.as_os_str().to_owned();
    temporary.push(".tmp");
    let temporary = PathBuf::from(temporary);
    let copied = std::fs::read(source)
        .and_then(|data| std::fs::File::create(&temporary)?.write_all(&data))
        .and_then(|()| std::fs::rename(&temporary, target));
    if copied.is_err() {
        let _ = std::fs::remove_file(&temporary);
    }
    copied
}

/// Puts the bundled pronouncing dictionary (from `bundled`) and its license in
/// `data`, and answers the dictionary's path there. Projects save that path, so
/// it has to last: where the app is installed can change from one run to the
/// next (an AppImage is mounted somewhere new each time). A newer dictionary
/// from an updated app replaces the old one.
fn install_cmudict(bundled: &Path, data: &Path) -> std::io::Result<PathBuf> {
    let dictionary = data.join("cmudict").join("cmudict.dict");
    install(&bundled.join("cmudict").join("cmudict.dict"), &dictionary)?;
    // The license isn't needed to find rhymes, so a failure there doesn't matter
    let _ = install(&bundled.join("cmudict").join("LICENSE"), &data.join("cmudict").join("LICENSE"));
    Ok(dictionary)
}

/// The pronouncing dictionary installed with the app, as a path that lasts: in
/// the data folder, else (if it can't be put there) where the app has it.
pub fn cmudict(app: &AppHandle) -> Option<PathBuf> {
    let bundled = folder(app)?;
    data_folder()
        .and_then(|data| install_cmudict(&bundled, &data).ok())
        .or_else(|| Some(bundled.join("cmudict").join("cmudict.dict")).filter(|path| path.is_file()))
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    fn temp_folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("rsans-gui-bundled-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(folder.join("bundled/cmudict")).unwrap();
        folder
    }

    #[test]
    fn the_dictionary_is_installed_in_the_data_folder() {
        let folder = temp_folder("install");
        fs::write(folder.join("bundled/cmudict/cmudict.dict"), "cat K AE1 T\n").unwrap();
        fs::write(folder.join("bundled/cmudict/LICENSE"), "license").unwrap();

        let installed = install_cmudict(&folder.join("bundled"), &folder.join("data")).unwrap();

        assert_eq!(installed, folder.join("data/cmudict/cmudict.dict"));
        assert_eq!(fs::read_to_string(&installed).unwrap(), "cat K AE1 T\n");
        assert_eq!(fs::read_to_string(folder.join("data/cmudict/LICENSE")).unwrap(), "license");
        assert!(!folder.join("data/cmudict/cmudict.dict.tmp").exists());
        fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn a_newer_bundled_dictionary_replaces_the_installed_one() {
        let folder = temp_folder("update");
        fs::write(folder.join("bundled/cmudict/cmudict.dict"), "cat K AE1 T\n").unwrap();
        install_cmudict(&folder.join("bundled"), &folder.join("data")).unwrap();
        fs::write(folder.join("bundled/cmudict/cmudict.dict"), "hat HH AE1 T\n").unwrap();

        let installed = install_cmudict(&folder.join("bundled"), &folder.join("data")).unwrap();

        assert_eq!(fs::read_to_string(installed).unwrap(), "hat HH AE1 T\n");
        fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn a_missing_bundled_dictionary_installs_nothing() {
        let folder = temp_folder("missing");
        assert!(install_cmudict(&folder.join("bundled"), &folder.join("data")).is_err());
        assert!(!folder.join("data/cmudict/cmudict.dict").exists());
        fs::remove_dir_all(&folder).unwrap();
    }
}
