// SublyCount-<version>.exe : installe, met à jour, répare et désinstalle SublyCount.
// /S silencieux · /D=dossier · /uninstall · /modifier · /purge (avec /uninstall, efface aussi les réglages)
#![windows_subsystem = "windows"]
mod charge;
mod interface;
mod journal;
mod moteur;
mod systeme;

use moteur::{Echec, Lieux};
use std::{path::{Path, PathBuf}, process::exit, sync::atomic::AtomicBool};

#[derive(Default, Debug, PartialEq)]
pub struct Demande {
    pub silencieux: bool,
    pub desinstaller: bool,
    pub modifier: bool,
    pub mise_a_jour: bool,
    pub purge: bool,
    pub dossier: Option<PathBuf>,
    pub depuis: Option<PathBuf>,
}

/// /D= accepte un chemin avec espaces, avec ou sans guillemets.
pub fn lire_demande(args: impl Iterator<Item = String>) -> Demande {
    let (mut d, mut suite) = (Demande::default(), None::<String>);
    for a in args {
        let bas = a.to_lowercase();
        if let Some(s) = suite.as_mut().filter(|_| !a.starts_with('/')) {
            s.push(' ');
            s.push_str(&a);
            continue;
        }
        match bas.as_str() {
            "/s" | "/silent" => d.silencieux = true,
            "/uninstall" => d.desinstaller = true,
            "/modifier" => d.modifier = true,
            "/update" => d.mise_a_jour = true,
            "/purge" => d.purge = true,
            _ if bas.starts_with("/d=") => suite = Some(a[3..].to_string()),
            _ if bas.starts_with("/from=") => d.depuis = Some(a[6..].into()),
            _ => {}
        }
    }
    d.dossier = suite.map(|s| PathBuf::from(s.trim().trim_matches('"').trim_end_matches('\\')));
    d
}

pub fn dossier_temporaire() -> PathBuf {
    std::env::temp_dir().join("sublycount-setup")
}

/// Un programme ne peut pas effacer son propre fichier. La copie installée se relance donc depuis le dossier temporaire.
fn deplacer_si_installe(d: &Demande) {
    let Ok(moi) = std::env::current_exe() else { return };
    if d.depuis.is_some() || !moi.file_name().is_some_and(|n| n.eq_ignore_ascii_case(moteur::DESINSTALLEUR)) {
        return;
    }
    let Some(ici) = moi.parent().filter(|p| p.join(moteur::LISTE).is_file()) else { return };
    let temp = dossier_temporaire();
    let copie = temp.join(moteur::DESINSTALLEUR);
    let r = std::fs::create_dir_all(&temp).and_then(|_| std::fs::copy(&moi, &copie)).and_then(|_| {
        std::process::Command::new(&copie).args(std::env::args_os().skip(1)).arg(format!("/FROM={}", ici.display())).current_dir(&temp).spawn()
    });
    match r {
        Ok(_) => {
            systeme::nettoyer_plus_tard(&temp);
            exit(0);
        }
        Err(e) => {
            journal::ecrire(&format!("Copie temporaire impossible : {e}"));
            if !d.silencieux {
                systeme::message("Windows refuse de préparer l'opération dans le dossier temporaire. Libère de la place, puis réessaie.");
            }
            exit(1);
        }
    }
}

fn silencieux(l: &Lieux, d: &Demande) -> i32 {
    let non = AtomicBool::new(false);
    if systeme::logiciel_ouvert() {
        journal::ecrire("SublyCount est ouvert, rien n'a été fait");
        return 2;
    }
    let existante = moteur::existante(l);
    let r = if d.desinstaller {
        match d.depuis.clone().or(existante.map(|e| e.dossier)) {
            Some(p) => moteur::desinstaller(l, &p, !d.purge, &non, &|_, _| {}),
            None => {
                journal::ecrire("SublyCount n'est pas installé");
                return 1;
            }
        }
    } else {
        let mut o = moteur::Options { dossier: d.dossier.clone().unwrap_or(l.dossier_defaut()), bureau: true, menu: true, demarrage: false };
        if let Some(e) = &existante {
            if moteur::comparer(&e.version, moteur::VERSION).is_gt() {
                journal::ecrire("Une version plus récente est déjà installée");
                return 1;
            }
            if d.dossier.as_deref().is_some_and(|p| !meme_dossier(p, &e.dossier)) {
                journal::ecrire("SublyCount est déjà installé dans un autre dossier. Désinstalle-le d'abord.");
                return 1;
            }
            o = moteur::options_existantes(l, e);
        }
        match std::env::current_exe() {
            Ok(moi) => moteur::installer(l, &o, &moi, &non, &|_, _| {}),
            Err(e) => Err(e.into()),
        }
    };
    match r {
        Ok(()) => 0,
        Err(Echec::Annule) => 3,
        Err(Echec::Erreur(m)) => {
            journal::ecrire(&m);
            1
        }
    }
}

pub fn meme_dossier(a: &Path, b: &Path) -> bool {
    let n = |p: &Path| p.to_string_lossy().trim_end_matches('\\').to_lowercase();
    n(a) == n(b)
}

fn main() {
    journal::ouvrir();
    let d = lire_demande(std::env::args().skip(1));
    journal::ecrire(&format!("Installateur {} démarré, build Windows {}", moteur::VERSION, systeme::build_windows()));
    deplacer_si_installe(&d);
    if !systeme::verrou_unique() {
        journal::ecrire("Un autre installateur est déjà ouvert");
        if !d.silencieux {
            systeme::message("L'installation de SublyCount est déjà ouverte dans une autre fenêtre.");
        }
        exit(1);
    }
    let Some(l) = Lieux::reels() else {
        journal::ecrire("Dossiers utilisateur introuvables");
        exit(1);
    };
    let code = if d.silencieux { silencieux(&l, &d) } else { interface::lancer(l, d) };
    journal::ecrire(&format!("Fin, code {code}"));
    exit(code);
}
