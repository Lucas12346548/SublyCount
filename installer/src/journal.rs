// Journal dans %TEMP%\sublycount_setup.log. Le dossier personnel est masqué : le nom de session Windows n'y figure pas.
use std::{fs::{File, OpenOptions}, io::Write, path::PathBuf, sync::Mutex};

static FICHIER: Mutex<Option<File>> = Mutex::new(None);

pub fn chemin() -> PathBuf {
    std::env::temp_dir().join("sublycount_setup.log")
}

pub fn ouvrir() {
    let p = chemin();
    let gros = std::fs::metadata(&p).map(|m| m.len() > 512 * 1024).unwrap_or(false);
    *FICHIER.lock().unwrap() = OpenOptions::new().create(true).write(true).append(!gros).truncate(gros).open(p).ok();
}

pub fn masquer(texte: &str) -> String {
    let mut s = texte.to_string();
    for (variable, mot) in [("LOCALAPPDATA", "%LOCALAPPDATA%"), ("APPDATA", "%APPDATA%"), ("USERPROFILE", "%USERPROFILE%")] {
        if let Ok(v) = std::env::var(variable) {
            if v.len() > 3 {
                s = remplacer(&s, &v, mot);
            }
        }
    }
    s
}

// Remplacement sans tenir compte des majuscules, comme les chemins Windows.
fn remplacer(s: &str, quoi: &str, par: &str) -> String {
    let (cible, mut out, mut i) = (quoi.to_lowercase(), String::new(), 0);
    while i < s.len() {
        let reste = &s[i..];
        if let Some(debut) = reste.get(..quoi.len()) {
            if debut.to_lowercase() == cible {
                out.push_str(par);
                i += quoi.len();
                continue;
            }
        }
        let c = reste.chars().next().unwrap();
        out.push(c);
        i += c.len_utf8();
    }
    out
}

pub fn ecrire(texte: &str) {
    if let Some(f) = FICHIER.lock().unwrap().as_mut() {
        let _ = writeln!(f, "{} {}", crate::systeme::horodatage(), masquer(texte));
    }
}
