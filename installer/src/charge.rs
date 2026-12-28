// Fichiers de l'application embarqués dans l'exe, décompressés en flux et contrôlés un par un.
use sha2::{Digest, Sha256};
use std::{fs::File, io::{self, Read, Write}, path::Path};

pub struct Fichier {
    pub nom: &'static str,
    pub taille: u64,
    pub sha: [u8; 32],
}

pub static FICHIERS: &[Fichier] = include!(concat!(env!("OUT_DIR"), "/fichiers.rs"));
static ARCHIVE: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/fichiers.zst"));

pub fn taille() -> u64 {
    FICHIERS.iter().map(|f| f.taille).sum()
}

pub fn hexa(h: &[u8]) -> String {
    h.iter().map(|b| format!("{b:02x}")).collect()
}

/// Copie `taille` octets et renvoie leur SHA-256. `suivre` reçoit chaque morceau écrit et peut tout arrêter.
pub fn copier(src: &mut dyn Read, dst: &mut dyn Write, taille: u64, suivre: &mut dyn FnMut(u64) -> io::Result<()>) -> io::Result<[u8; 32]> {
    let (mut reste, mut h, mut b) = (taille, Sha256::new(), vec![0u8; 65536]);
    while reste > 0 {
        let n = src.read(&mut b[..reste.min(65536) as usize])?;
        if n == 0 {
            return Err(io::ErrorKind::UnexpectedEof.into());
        }
        dst.write_all(&b[..n])?;
        h.update(&b[..n]);
        reste -= n as u64;
        suivre(n as u64)?;
    }
    Ok(h.finalize().into())
}

pub fn extraire(vers: &Path, suivre: &mut dyn FnMut(&str, u64) -> io::Result<()>) -> io::Result<()> {
    extraire_de(ARCHIVE, vers, suivre)
}

pub fn extraire_de(archive: &[u8], vers: &Path, suivre: &mut dyn FnMut(&str, u64) -> io::Result<()>) -> io::Result<()> {
    let mut flux = zstd::stream::read::Decoder::new(archive)?;
    for f in FICHIERS {
        let p = vers.join(f.nom);
        std::fs::create_dir_all(p.parent().unwrap())?;
        let mut sortie = File::create(&p)?;
        let sha = copier(&mut flux, &mut sortie, f.taille, &mut |n| suivre(f.nom, n))?;
        if sha != f.sha {
            return Err(io::Error::new(io::ErrorKind::InvalidData, crate::langue::avec("setup.log.damaged", &[&f.nom])));
        }
        sortie.sync_all()?;
    }
    Ok(())
}

pub fn empreinte(p: &Path) -> io::Result<[u8; 32]> {
    let mut f = File::open(p)?;
    let t = f.metadata()?.len();
    copier(&mut f, &mut io::sink(), t, &mut |_| Ok(()))
}
