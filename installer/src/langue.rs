// Langue de l'installateur : celle choisie dans SublyCount si elle est enregistrée, sinon celle de Windows, sinon le français.
// Les textes viennent de langues/fr.json, en.json et es.json, transformés en table par build.rs.
use std::{path::Path, sync::atomic::{AtomicUsize, Ordering::Relaxed}};
use windows_sys::Win32::Globalization::GetUserDefaultUILanguage;

include!(concat!(env!("OUT_DIR"), "/textes.rs"));
static LANGUE: AtomicUsize = AtomicUsize::new(0);

/// Rang dans LANGUES pour un identifiant Windows, sans tenir compte du pays.
pub fn de_windows(id: u16) -> usize {
    match id & 0x3ff { 0x09 => 1, 0x0a => 2, _ => 0 }
}

/// Lit la clé Language des réglages, sans analyser le reste.
pub fn reglage(json: &str) -> Option<usize> {
    let reste = json.split("\"Language\"").nth(1)?.trim_start().strip_prefix(':')?.trim_start().strip_prefix('"')?;
    LANGUES.iter().position(|c| *c == reste.split('"').next().unwrap_or(""))
}

pub fn choisir(donnees: Option<&Path>) {
    let choisie = donnees.and_then(|d| std::fs::read_to_string(d.join("session-comptes.json")).ok()).and_then(|t| reglage(&t));
    LANGUE.store(choisie.unwrap_or_else(|| de_windows(unsafe { GetUserDefaultUILanguage() })), Relaxed);
}

pub fn rang() -> usize {
    LANGUE.load(Relaxed)
}

pub fn t(cle: &str) -> &'static str {
    match TEXTES.binary_search_by(|(k, _)| (*k).cmp(cle)) { Ok(i) => TEXTES[i].1[rang()], Err(_) => "" }
}

/// {0} et {1} sont remplacés par les valeurs, sans relire ces valeurs.
pub fn avec(cle: &str, valeurs: &[&dyn std::fmt::Display]) -> String {
    let mut s = String::new();
    let mut reste = t(cle);
    while let Some(i) = reste.find('{') {
        s.push_str(&reste[..i]);
        match (reste.as_bytes().get(i + 1), reste.as_bytes().get(i + 2)) {
            (Some(n @ b'0'..=b'9'), Some(b'}')) if ((n - b'0') as usize) < valeurs.len() => {
                s += &valeurs[(n - b'0') as usize].to_string();
                reste = &reste[i + 3..];
            }
            _ => {
                s.push('{');
                reste = &reste[i + 1..];
            }
        }
    }
    s + reste
}

pub fn conditions() -> &'static str {
    [include_str!("../conditions.txt"), include_str!("../conditions.en.txt"), include_str!("../conditions.es.txt")][rang()].trim()
}
