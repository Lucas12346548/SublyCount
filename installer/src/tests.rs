use super::*;
use std::{collections::BTreeMap, sync::atomic::AtomicU32};

static NUMERO: AtomicU32 = AtomicU32::new(0);

struct Banc {
    racine: PathBuf,
    cle: String,
    l: Lieux,
    moi: PathBuf,
}
impl Banc {
    fn neuf() -> Self {
        let n = format!("sublycount-test-{}-{}", std::process::id(), NUMERO.fetch_add(1, SeqCst));
        let racine = std::env::temp_dir().join(&n);
        let cle = format!("Software\\{n}");
        for d in ["Bureau", "Menu", "Données", "Programmes"] {
            fs::create_dir_all(racine.join(d)).unwrap();
        }
        let moi = racine.join("installateur.exe");
        fs::write(&moi, vec![7u8; 300_000]).unwrap();
        let l = Lieux { bureau: racine.join("Bureau"), menu: racine.join("Menu"), donnees: racine.join("Données"), programmes: racine.join("Programmes"), cle_app: format!("{cle}-app"), cle_demarrage: format!("{cle}-run"), cles_navigateurs: vec![format!("{cle}-nav")] };
        Banc { racine, cle, l, moi }
    }
    fn options(&self, d: &str) -> Options {
        Options { dossier: self.l.programmes.join(d), bureau: true, menu: true, demarrage: true }
    }
    fn installer(&self, o: &Options) -> Result<(), Echec> {
        installer(&self.l, o, &self.moi, &AtomicBool::new(false), &|_, _| {})
    }
    /// Annule dès que la progression atteint `seuil`.
    fn installer_puis_annuler(&self, o: &Options, seuil: f32) -> Result<(), Echec> {
        let a = AtomicBool::new(false);
        installer(&self.l, o, &self.moi, &a, &|p, _| if p >= seuil { a.store(true, SeqCst) })
    }
    fn desinstaller(&self, d: &Path, garder: bool) -> Result<(), Echec> {
        desinstaller(&self.l, d, garder, &AtomicBool::new(false), &|_, _| {})
    }
    /// Photo complète : dossiers, contenus et clés de registre.
    fn photo(&self) -> (BTreeMap<PathBuf, Option<Vec<u8>>>, Vec<Option<Vec<systeme::Valeur>>>) {
        fn aller(d: &Path, m: &mut BTreeMap<PathBuf, Option<Vec<u8>>>) {
            for e in fs::read_dir(d).unwrap() {
                let p = e.unwrap().path();
                if p.is_dir() { m.insert(p.clone(), None); aller(&p, m) } else { let b = fs::read(&p).unwrap(); m.insert(p, Some(b)); }
            }
        }
        let mut m = BTreeMap::new();
        aller(&self.racine, &mut m);
        let nav = format!("{}\\com.sublycount.app", self.l.cles_navigateurs[0]);
        let vide = |v: Option<Vec<systeme::Valeur>>| v.filter(|v| !v.is_empty());
        (m, vec![vide(systeme::lire_cle(&self.l.cle_app)), vide(systeme::lire_cle(&self.l.cle_demarrage)), vide(systeme::lire_cle(&nav))])
    }
    /// Recrée une installation 1.40, sans liste de fichiers.
    fn ancienne_version(&self) -> PathBuf {
        let d = self.l.programmes.join("SublyCount");
        for f in ANCIENS_FICHIERS.lines() {
            fs::create_dir_all(d.join(f).parent().unwrap()).unwrap();
            fs::write(d.join(f), format!("ancien {f}")).unwrap();
        }
        fs::write(self.l.bureau.join("SublyCount.lnk"), "ancien raccourci").unwrap();
        for (n, v) in [("DisplayVersion", "1.40"), ("InstallLocation", d.to_str().unwrap()), ("UninstallString", "vieux")] {
            systeme::ecrire_texte(&self.l.cle_app, n, v).unwrap();
        }
        fs::write(self.l.donnees.join("session-comptes.json"), "réglages").unwrap();
        d
    }
    fn complet(&self, d: &Path) {
        for f in charge::FICHIERS {
            assert_eq!(charge::empreinte(&d.join(f.nom)).unwrap(), f.sha, "{}", f.nom);
        }
        assert_eq!(fs::read(d.join(DESINSTALLEUR)).unwrap(), fs::read(&self.moi).unwrap());
        for t in [NOUVEAU, ANCIEN, CORBEILLE] {
            assert!(!d.join(t).exists(), "{t}");
        }
    }
}
impl Drop for Banc {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.racine);
        for s in ["-app", "-run", "-nav\\com.sublycount.app", "-nav"] {
            let _ = systeme::effacer_cle(&format!("{}{s}", self.cle));
        }
    }
}

#[test]
fn neuve_puis_desinstallation_avec_espaces_et_accents() {
    let b = Banc::neuf();
    let avant = b.photo();
    let o = b.options("Été à Noël\\Mes logiciels\\SublyCount");
    b.installer(&o).unwrap();
    b.complet(&o.dossier);
    let e = existante(&b.l).unwrap();
    assert_eq!((e.version.as_str(), &e.dossier), (VERSION, &o.dossier));
    assert!(b.l.lien_bureau().is_file() && b.l.lien_menu().is_file());
    assert_eq!(systeme::lire_texte(&b.l.cle_demarrage, "sublycount").unwrap(), format!("\"{}\"", o.dossier.join("SublyCount.exe").display()));
    b.desinstaller(&o.dossier, true).unwrap();
    assert_eq!(b.photo(), avant);
}

#[test]
fn mise_a_jour_depuis_la_version_140() {
    let b = Banc::neuf();
    let d = b.ancienne_version();
    fs::write(d.join("source\\ma note.txt"), "à moi").unwrap();
    let e = existante(&b.l).unwrap();
    let o = options_existantes(&b.l, &e);
    assert!(o.bureau && !o.menu && !o.demarrage && comparer(&e.version, VERSION).is_lt());
    b.installer(&o).unwrap();
    b.complet(&d);
    assert!(!d.join("Desinstaller.exe").exists() && !d.join("source\\main.cpp").exists() && !b.l.lien_menu().exists());
    assert_eq!(fs::read_to_string(d.join("source\\ma note.txt")).unwrap(), "à moi");
    assert_eq!(fs::read_to_string(b.l.donnees.join("session-comptes.json")).unwrap(), "réglages");
    b.desinstaller(&d, true).unwrap();
    assert!(d.join("source\\ma note.txt").exists() && !d.join("SublyCount.exe").exists());
}

#[test]
fn aucun_dossier_vide_apres_la_version_140() {
    let b = Banc::neuf();
    let d = b.ancienne_version();
    b.installer(&b.options("SublyCount")).unwrap();
    assert!(!d.join("source").exists() && d.join("Extension-Chrome-Brave").is_dir());
    b.desinstaller(&d, true).unwrap();
    assert!(!d.exists());
}

#[test]
fn annulation_a_chaque_etape() {
    for mise_a_jour in [false, true] {
        let b = Banc::neuf();
        if mise_a_jour {
            b.ancienne_version();
        }
        let avant = b.photo();
        let o = b.options(if mise_a_jour { "SublyCount" } else { "Nouveau\\SublyCount" });
        for i in 0..=48 {
            let r = b.installer_puis_annuler(&o, i as f32 / 50.0);
            assert!(matches!(r, Err(Echec::Annule)), "{i} {r:?}");
            assert!(b.photo() == avant, "étape {i}, mise à jour {mise_a_jour}");
        }
    }
}

#[test]
fn annulation_de_la_desinstallation() {
    let b = Banc::neuf();
    let o = b.options("SublyCount");
    b.installer(&o).unwrap();
    let nav = format!("{}\\com.sublycount.app", b.l.cles_navigateurs[0]);
    systeme::ecrire_texte(&nav, "", b.l.donnees.join("native\\com.sublycount.app.json").to_str().unwrap()).unwrap();
    let avant = b.photo();
    for i in 0..=15 {
        let a = AtomicBool::new(false);
        let r = desinstaller(&b.l, &o.dossier, true, &a, &|p, _| if p >= i as f32 / 20.0 { a.store(true, SeqCst) });
        assert!(matches!(r, Err(Echec::Annule)) && b.photo() == avant, "étape {i}");
    }
    b.desinstaller(&o.dossier, true).unwrap();
    assert!(systeme::lire_cle(&nav).is_none());
}

#[test]
fn fichier_bloque_puis_retour_en_arriere() {
    use std::os::windows::fs::OpenOptionsExt;
    let b = Banc::neuf();
    let d = b.ancienne_version();
    let avant = b.photo();
    let tenu = fs::OpenOptions::new().read(true).share_mode(1).open(d.join("sublycount.ico")).unwrap();
    let r = b.installer(&b.options("SublyCount"));
    assert!(matches!(r, Err(Echec::Erreur(ref m)) if m.contains("utilisé") || m.contains("refuse")), "{r:?}");
    drop(tenu);
    assert!(b.photo() == avant);
}

#[test]
fn reparation() {
    let b = Banc::neuf();
    let o = b.options("SublyCount");
    b.installer(&o).unwrap();
    fs::write(b.l.donnees.join("session-comptes.json"), "réglages").unwrap();
    fs::write(o.dossier.join("SublyCount.exe"), "abîmé").unwrap();
    fs::remove_file(o.dossier.join("sublycount-host.exe")).unwrap();
    b.installer(&options_existantes(&b.l, &existante(&b.l).unwrap())).unwrap();
    b.complet(&o.dossier);
    assert_eq!(fs::read_to_string(b.l.donnees.join("session-comptes.json")).unwrap(), "réglages");
    b.desinstaller(&o.dossier, true).unwrap();
    assert!(!o.dossier.exists());
}

#[test]
fn coupure_de_courant_pendant_l_echange() {
    let b = Banc::neuf();
    let d = b.ancienne_version();
    fs::create_dir_all(d.join(ANCIEN)).unwrap();
    fs::create_dir_all(d.join(NOUVEAU)).unwrap();
    fs::rename(d.join("SublyCount.exe"), d.join(ANCIEN).join("SublyCount.exe")).unwrap();
    fs::write(d.join("SublyCount.exe"), "à moitié").unwrap();
    reprendre(&d).unwrap();
    assert_eq!(fs::read_to_string(d.join("SublyCount.exe")).unwrap(), "ancien SublyCount.exe");
    b.installer(&b.options("SublyCount")).unwrap();
    b.complet(&d);
}

#[test]
fn archive_abimee() {
    let b = Banc::neuf();
    let mut a = include_bytes!(concat!(env!("OUT_DIR"), "/fichiers.zst")).to_vec();
    let milieu = a.len() / 2;
    a[milieu] ^= 0x55;
    assert!(charge::extraire_de(&a, &b.racine.join("x"), &mut |_, _| Ok(())).is_err());
    let court = &a[..milieu - 10];
    assert!(charge::extraire_de(court, &b.racine.join("y"), &mut |_, _| Ok(())).is_err());
}

#[test]
fn reglages_effaces_sur_demande() {
    let b = Banc::neuf();
    let o = b.options("SublyCount");
    b.installer(&o).unwrap();
    fs::create_dir_all(b.l.donnees.join("native")).unwrap();
    for f in ["session-comptes.json", "liaison-locale.txt", "native\\com.sublycount.app.json", "photo de vacances.png"] {
        fs::write(b.l.donnees.join(f), "x").unwrap();
    }
    b.desinstaller(&o.dossier, false).unwrap();
    let reste: Vec<_> = fs::read_dir(&b.l.donnees).unwrap().map(|e| e.unwrap().file_name()).collect();
    assert_eq!(reste, ["photo de vacances.png"]);
}

#[test]
fn dossier_de_l_utilisateur_jamais_supprime() {
    let b = Banc::neuf();
    let o = b.options("Mes affaires");
    fs::create_dir_all(o.dossier.join("Images")).unwrap();
    fs::write(o.dossier.join("Images\\chat.png"), "chat").unwrap();
    let avant = b.photo();
    b.installer(&o).unwrap();
    b.desinstaller(&o.dossier, true).unwrap();
    assert_eq!(b.photo(), avant);
    fs::write(o.dossier.join("LIRE-MOI.html"), "à moi").unwrap();
    assert!(verifier_dossier(&o.dossier, false).unwrap_err().contains("LIRE-MOI.html"));
    // Même vide, un dossier qui existait déjà reste.
    let vide = b.options("Vide");
    fs::create_dir(&vide.dossier).unwrap();
    b.installer(&vide).unwrap();
    b.desinstaller(&vide.dossier, true).unwrap();
    assert!(vide.dossier.is_dir());
}

#[test]
fn chemins_refuses() {
    for d in ["", "SublyCount", "C:\\", "C:\\a\\..\\b", "C:\\a?b", "C:\\Windows\\SublyCount", "\\\\serveur\\partage\\x", "Q:\\x"] {
        assert!(verifier_dossier(Path::new(d), false).is_err(), "{d}");
    }
    for n in ["..\\x", "C:\\x", "\\x", "a\\..\\..\\b", ""] {
        assert!(!nom_sur(n), "{n}");
    }
}

#[test]
fn arguments_versions_et_journal() {
    let lire = |v: &[&str]| crate::lire_demande(v.iter().map(|s| s.to_string()));
    let d = lire(&["/S", "/D=C:\\Mes", "jeux", "été\\SublyCount\\"]);
    assert!(d.silencieux && d.dossier.unwrap() == Path::new("C:\\Mes jeux été\\SublyCount"));
    let d = lire(&["/d=C:\\Mes jeux", "/s"]);
    assert!(d.silencieux && d.dossier.unwrap() == Path::new("C:\\Mes jeux"));
    assert!(lire(&["/uninstall", "/PURGE"]).purge);
    assert!(comparer("1.40", "1.40.0").is_eq() && comparer("1.9.0", "1.10.0").is_lt() && comparer("2.0.0", "1.99.9").is_gt());
    let p = std::env::var("USERPROFILE").unwrap();
    assert_eq!(journal::masquer(&format!("dans {}\\x", p.to_uppercase())), "dans %USERPROFILE%\\x");
}

#[test]
fn langues() {
    assert_eq!([0x040c, 0x0c0c, 0x0409, 0x0809, 0x0c0a, 0x080a, 0x0407].map(langue::de_windows), [0, 0, 1, 1, 2, 2, 0]);
    assert_eq!(langue::reglage("{\"AutoStart\":true,\"Language\":\"es\"}"), Some(2));
    assert_eq!(langue::reglage("{ \"Language\" : \"en\" }"), Some(1));
    for vide in ["{\"Language\":\"auto\"}", "{}", "", "{\"Language\":", "{\"Language\":3}"] {
        assert_eq!(langue::reglage(vide), None, "{vide}");
    }
    assert_eq!(langue::avec("setup.space", &[&"{1}", &"b"]), t("setup.space").replace("{0}", "\u{1}").replace("{1}", "b").replace('\u{1}', "{1}"));
    assert!(!t("setup.next").is_empty() && t("absente").is_empty() && langue::conditions().contains("MIT"));
}
