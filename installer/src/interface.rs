// Relie les écrans Slint au moteur. Le travail tourne dans un thread à part, la fenêtre ne gèle jamais.
use crate::{journal, moteur::{self, Echec, Existante, Lieux, Options}, systeme, Demande};
use slint::{ComponentHandle, SharedString, Timer, TimerMode, Weak};
use std::{cell::{Cell, RefCell}, path::{Path, PathBuf}, rc::Rc, sync::{atomic::{AtomicBool, Ordering::SeqCst}, Arc}, time::{Duration, Instant}};
use windows_sys::Win32::{Foundation::*, Graphics::{Dwm::*, Gdi::*}, UI::{HiDpi::*, Input::KeyboardAndMouse::ReleaseCapture, WindowsAndMessaging::*}};

slint::include_modules!();

#[derive(Clone, Copy, PartialEq, Debug)]
enum Action {
    Installer,
    MettreAJour,
    Reparer,
    Desinstaller,
}

struct App {
    f: Weak<Fenetre>,
    l: Lieux,
    existante: Option<Existante>,
    depuis: Option<PathBuf>,
    action: Cell<Action>,
    annuler: Arc<AtomicBool>,
    code: Cell<i32>,
    fini: Cell<bool>,
    attente: Timer,
    auto: bool,
}

fn poignee(f: &Fenetre) -> Option<HWND> {
    use slint::winit_030::winit::raw_window_handle::{HasWindowHandle, RawWindowHandle};
    match f.window().window_handle().window_handle().ok()?.as_raw() {
        RawWindowHandle::Win32(h) => Some(h.hwnd.get() as HWND),
        _ => None,
    }
}

/// Coins arrondis : Windows 11 les dessine, Windows 10 passe par une découpe à refaire quand l'échelle change.
fn arrondir(h: HWND, derniere: &Cell<(i32, i32)>) {
    unsafe {
        if systeme::build_windows() >= 22000 {
            if derniere.get() == (0, 0) {
                let v = DWMWCP_ROUND;
                DwmSetWindowAttribute(h, DWMWA_WINDOW_CORNER_PREFERENCE as u32, &v as *const _ as *const _, 4);
                derniere.set((1, 1));
            }
            return;
        }
        let mut r: RECT = std::mem::zeroed();
        GetWindowRect(h, &mut r);
        let t = (r.right - r.left, r.bottom - r.top);
        if t != derniere.get() && t.0 > 0 {
            let d = 20 * t.0 / 960;
            SetWindowRgn(h, CreateRoundRectRgn(0, 0, t.0 + 1, t.1 + 1, d, d), 1);
            derniere.set(t);
        }
    }
}

/// Réduction par moyenne de surface, couleurs prémultipliées : bords lisses à 100, 125, 150 et 200 %.
fn reduire(src: &slint::SharedPixelBuffer<slint::Rgba8Pixel>, cote: u32) -> slint::Image {
    let (n, p) = (src.width() as f32, src.as_slice());
    let pas = n / cote as f32;
    let parts = |i: u32| {
        let (a, b) = (i as f32 * pas, ((i + 1) as f32 * pas).min(n));
        (a as usize..(b.ceil() as usize).min(n as usize)).map(move |k| (k, (b.min(k as f32 + 1.0) - a.max(k as f32)).max(0.0))).collect::<Vec<_>>()
    };
    let axes: Vec<_> = (0..cote).map(parts).collect();
    let mut out = slint::SharedPixelBuffer::<slint::Rgba8Pixel>::new(cote, cote);
    for (i, px) in out.make_mut_slice().iter_mut().enumerate() {
        let (mut s, mut total) = ([0f32; 4], 0f32);
        for &(y, py) in &axes[i / cote as usize] {
            for &(x, qx) in &axes[i % cote as usize] {
                let (c, q) = (p[y * n as usize + x], py * qx);
                let a = c.a as f32 * q;
                s[0] += c.r as f32 * a;
                s[1] += c.g as f32 * a;
                s[2] += c.b as f32 * a;
                s[3] += a;
                total += q;
            }
        }
        // s vaut couleur x alpha : diviser par la surface et par 255 donne la couleur prémultipliée.
        let v = |k: usize| (s[k] / total / 255.0 + 0.5) as u8;
        *px = slint::Rgba8Pixel { r: v(0), g: v(1), b: v(2), a: (s[3] / total + 0.5) as u8 };
    }
    slint::Image::from_rgba8_premultiplied(out)
}

fn poser_logos(f: &Fenetre, echelle: f32) {
    let g = f.global::<Logos>();
    if let Some(src) = g.get_source().to_rgba8() {
        let t = |n: f32| reduire(&src, (n * echelle).round() as u32);
        g.set_grand(t(184.0));
        g.set_moyen(t(92.0));
        g.set_bas(t(40.0));
        g.set_barre(t(32.0));
    }
}

fn centrer(f: &Fenetre) {
    unsafe {
        let mut p: POINT = std::mem::zeroed();
        GetCursorPos(&mut p);
        let m = MonitorFromPoint(p, MONITOR_DEFAULTTOPRIMARY);
        let mut i: MONITORINFO = std::mem::zeroed();
        i.cbSize = size_of::<MONITORINFO>() as u32;
        let (mut x, mut y) = (96, 96);
        GetDpiForMonitor(m, MDT_EFFECTIVE_DPI, &mut x, &mut y);
        if GetMonitorInfoW(m, &mut i) != 0 {
            let (w, h) = (960 * x as i32 / 96, 540 * y as i32 / 96);
            let r = i.rcWork;
            f.window().set_position(slint::PhysicalPosition::new(r.left + (r.right - r.left - w) / 2, (r.top + (r.bottom - r.top - h) / 2).max(r.top)));
        }
    }
}

impl App {
    fn f(&self) -> Fenetre {
        self.f.unwrap()
    }
    fn dossier(&self) -> PathBuf {
        PathBuf::from(self.f().get_dossier().trim().trim_end_matches('\\'))
    }
    fn controler_dossier(&self) {
        let (f, d) = (self.f(), self.dossier());
        f.set_espace_libre(systeme::espace_libre(&d).map(moteur::taille_lisible).unwrap_or("inconnu".into()).into());
        f.set_erreur_dossier(moteur::verifier_dossier(&d, false).err().unwrap_or_default().into());
    }
    fn quitter(&self, code: i32) {
        self.code.set(code);
        let _ = slint::quit_event_loop();
    }

    fn demarrer(self: &Rc<Self>, a: Action) {
        self.action.set(a);
        if systeme::logiciel_ouvert() {
            let f = self.f();
            f.set_ouvert_texte("Le logiciel doit être fermé pour continuer. Ses réglages sont enregistrés à la fermeture.".into());
            f.set_fermeture_en_cours(false);
            f.set_logiciel_ouvert(true);
            f.invoke_reprendre_clavier();
        } else {
            self.travailler();
        }
    }

    /// Attend la fermeture du logiciel sans jamais le forcer.
    fn attendre_fermeture(self: &Rc<Self>, secondes: u64) {
        let (moi, debut) = (self.clone(), Instant::now());
        self.attente.start(TimerMode::Repeated, Duration::from_millis(200), move || {
            let f = moi.f();
            if !systeme::logiciel_ouvert() {
                moi.attente.stop();
                f.set_logiciel_ouvert(false);
                f.set_fermeture_en_cours(false);
                moi.travailler();
            } else if debut.elapsed().as_secs() >= secondes {
                moi.attente.stop();
                f.set_ouvert_texte("SublyCount ne s'est pas fermé. Ferme-le toi-même, aussi près de l'horloge, puis clique sur Fermer et continuer.".into());
                f.set_fermeture_en_cours(false);
                f.set_logiciel_ouvert(true);
            }
        });
    }

    fn travailler(self: &Rc<Self>) {
        let (f, a) = (self.f(), self.action.get());
        let o = match (&self.existante, a) {
            (Some(e), Action::MettreAJour | Action::Reparer | Action::Desinstaller) => moteur::options_existantes(&self.l, e),
            _ => Options { dossier: self.dossier(), bureau: f.get_bureau(), menu: f.get_menu(), demarrage: f.get_avec_windows() },
        };
        self.annuler.store(false, SeqCst);
        f.set_action_haut(match a { Action::Installer => "Installation de", Action::MettreAJour => "Mise à jour de", Action::Reparer => "Réparation de", Action::Desinstaller => "Désinstallation de" }.into());
        f.set_progression(0.0);
        f.set_etape("Préparation".into());
        f.set_arret_demande(false);
        f.set_ecran(Ecran::Installation);
        f.invoke_reprendre_clavier();
        let (faible, l, annuler, garder) = (self.f.clone(), self.l.clone(), self.annuler.clone(), f.get_garder_reglages());
        let dossier = self.depuis.clone().unwrap_or(o.dossier.clone());
        let debut = Instant::now();
        std::thread::spawn(move || {
            let vue = faible.clone();
            let progres = move |p: f32, e: &str| {
                let e = SharedString::from(e);
                let _ = vue.upgrade_in_event_loop(move |f| {
                    f.set_progression(p);
                    f.set_etape(e);
                });
            };
            let r = if a == Action::Desinstaller {
                moteur::desinstaller(&l, &dossier, garder, &annuler, &progres)
            } else {
                std::env::current_exe().map_err(Echec::from).and_then(|moi| moteur::installer(&l, &o, &moi, &annuler, &progres))
            };
            // La copie peut finir avant même l'apparition de l'écran : il reste au moins une seconde, sans ralentir le travail.
            std::thread::sleep(Duration::from_millis(1000).saturating_sub(debut.elapsed()));
            let _ = faible.upgrade_in_event_loop(move |f| f.invoke_travail_fini(match r { Ok(()) => 0, Err(Echec::Annule) => 1, Err(Echec::Erreur(ref m)) => { f.set_erreur_texte(m.into()); 2 } }));
        });
    }

    fn termine(&self, resultat: i32) {
        let (f, a) = (self.f(), self.action.get());
        let nom = match a { Action::Installer => "Installation", Action::MettreAJour => "Mise à jour", Action::Reparer => "Réparation", Action::Desinstaller => "Désinstallation" };
        if resultat == 0 {
            self.fini.set(true);
            f.set_fin_haut(nom.into());
            f.set_fin_lancable(a != Action::Desinstaller);
            f.set_fin_texte(match a {
                Action::Installer => "SublyCount est prêt sur ton PC.".to_string(),
                Action::MettreAJour => format!("Tu as maintenant la version {}. Tes réglages sont gardés.", moteur::VERSION),
                Action::Reparer => "Tous les fichiers ont été remis en place. Tes réglages sont gardés.".into(),
                Action::Desinstaller if f.get_garder_reglages() => "SublyCount a été retiré. Tes réglages sont gardés.".into(),
                Action::Desinstaller => "SublyCount et ses réglages ont été retirés.".into(),
            }.into());
            if self.auto {
                self.lancer_logiciel();
                return self.quitter(0);
            }
            f.set_ecran(Ecran::Fin);
        } else {
            f.set_erreur_haut(nom.into());
            f.set_erreur_bas(if resultat == 1 { "annulée" } else { "interrompue" }.into());
            if resultat == 1 {
                f.set_erreur_texte("Tout est comme avant sur ton PC.".into());
            } else {
                f.set_erreur_texte(format!("{} Tout a été remis comme avant.", f.get_erreur_texte()).into());
            }
            f.set_ecran(Ecran::Erreur);
        }
        f.invoke_reprendre_clavier();
    }

    fn lancer_logiciel(&self) {
        let d = match (&self.existante, self.action.get()) { (Some(e), Action::MettreAJour | Action::Reparer) => e.dossier.clone(), _ => self.dossier() };
        if let Err(e) = std::process::Command::new(d.join("SublyCount.exe")).current_dir(&d).spawn() {
            journal::ecrire(&format!("Lancement impossible : {e}"));
            systeme::message("SublyCount est installé, mais Windows n'a pas pu le lancer. Ouvre-le depuis le menu Démarrer.");
        }
    }

    fn suivant(self: &Rc<Self>) {
        let f = self.f();
        match f.get_ecran() {
            Ecran::Accueil => {
                self.controler_dossier();
                f.set_ecran(Ecran::Options);
                f.invoke_reprendre_clavier();
            }
            Ecran::Options => {
                self.controler_dossier();
                if f.get_erreur_dossier().is_empty() {
                    self.demarrer(Action::Installer);
                }
            }
            Ecran::Desinstallation => self.demarrer(Action::Desinstaller),
            Ecran::Erreur => self.demarrer(self.action.get()),
            Ecran::Fin => {
                if f.get_fin_lancable() && f.get_lancer() {
                    self.lancer_logiciel();
                }
                self.quitter(0);
            }
            _ => {}
        }
    }

    fn annuler(&self) {
        if self.f().get_ecran() == Ecran::Installation {
            journal::ecrire("Annulation demandée");
            self.annuler.store(true, SeqCst);
            self.f().set_arret_demande(true);
        } else {
            self.quitter(if self.fini.get() { 0 } else { 3 });
        }
    }
}

pub fn lancer(l: Lieux, d: Demande) -> i32 {
    let debut = Instant::now();
    // Rendu par le processeur : aucun pilote graphique ni composant Windows en plus.
    std::env::set_var("SLINT_BACKEND", "winit-software");
    let f = match Fenetre::new() {
        Ok(f) => f,
        Err(e) => {
            journal::ecrire(&format!("Fenêtre impossible : {e}"));
            systeme::message("L'installateur ne peut pas afficher sa fenêtre. Essaie l'installation silencieuse avec /S.");
            return 1;
        }
    };
    let existante = moteur::existante(&l);
    if d.desinstaller && existante.is_none() && d.depuis.is_none() {
        systeme::message("SublyCount n'est pas installé sur ce PC.");
        return 1;
    }
    f.set_version(moteur::VERSION.into());
    f.set_maj_auto(env!("SUBLYCOUNT_MAJ") == "1");
    f.set_conditions(include_str!("../conditions.txt").trim().into());
    f.set_espace_requis(moteur::taille_lisible(moteur::espace_requis()).into());
    f.set_dossier(d.dossier.clone().unwrap_or(l.dossier_defaut()).display().to_string().into());
    if let Some(e) = &existante {
        let ordre = moteur::comparer(&e.version, moteur::VERSION);
        f.set_version_installee(e.version.as_str().into());
        f.set_maj_possible(ordre.is_lt());
        f.set_reparer_possible(ordre.is_eq());
        f.set_maj_detail(if ordre.is_lt() { format!("Passe à la version {}.", moteur::VERSION) } else if ordre.is_eq() { "Tu as déjà cette version.".into() } else { format!("Ta version est plus récente que la {}.", moteur::VERSION) }.into());
        f.set_reparer_detail(if ordre.is_eq() { "Remet les fichiers et les raccourcis en place." } else if ordre.is_lt() { "La mise à jour remplace déjà tous les fichiers." } else { "Utilise l'installateur de ta version." }.into());
        f.set_ecran(Ecran::Maintenance);
    }
    if d.desinstaller || d.modifier {
        f.set_titre_barre(if d.desinstaller { "Désinstallation de SublyCount" } else { "Modification de SublyCount" }.into());
    } else {
        f.set_titre_barre(concat!("Installation de SublyCount ", env!("SUBLYCOUNT_VERSION")).into());
    }
    if d.desinstaller {
        f.set_ecran(Ecran::Desinstallation);
    }
    let auto = d.mise_a_jour && f.get_maj_possible();
    let app = Rc::new(App { f: f.as_weak(), l, existante, depuis: d.depuis, action: Cell::new(Action::Installer), annuler: Arc::default(), code: Cell::new(3), fini: Cell::new(false), attente: Timer::default(), auto });

    macro_rules! relier {
        ($evenement:ident, |$a:ident $(, $p:ident)*| $corps:expr) => {{ let $a = app.clone(); f.$evenement(move |$($p),*| { $corps; }); }};
    }
    relier!(on_suivant, |a| a.suivant());
    relier!(on_annuler, |a| a.annuler());
    relier!(on_fermer, |a| a.annuler());
    relier!(on_reduire, |a| a.f().window().set_minimized(true));
    relier!(on_travail_fini, |a, r| a.termine(r));
    relier!(on_choisir_maj, |a| a.demarrer(Action::MettreAJour));
    relier!(on_choisir_reparer, |a| a.demarrer(Action::Reparer));
    relier!(on_choisir_desinstaller, |a| { a.f().set_ecran(Ecran::Desinstallation); a.f().invoke_reprendre_clavier() });
    relier!(on_ouvrir_journal, |_a| systeme::ouvrir(&journal::chemin()));
    relier!(on_dossier_change, |a, _t| a.controler_dossier());
    relier!(on_renoncer_fermeture, |a| { a.attente.stop(); a.f().set_logiciel_ouvert(false); if a.auto { a.quitter(3) } });
    relier!(on_fermer_logiciel, |a| { a.f().set_fermeture_en_cours(true); systeme::demander_fermeture(); a.attendre_fermeture(15) });
    relier!(on_parcourir, |a| {
        let mut depart = a.dossier();
        while !depart.is_dir() && depart.pop() {}
        let f = a.f();
        if let Some(p) = rfd::FileDialog::new().set_title("Où installer SublyCount ?").set_directory(&depart).set_parent(&f.window().window_handle()).pick_folder() {
            // Un sous-dossier dédié évite de mélanger les fichiers avec les tiens.
            let p: PathBuf = if p.file_name().is_some_and(|n| n.eq_ignore_ascii_case("SublyCount")) { p } else { Path::new(&p).join("SublyCount") };
            f.set_dossier(p.display().to_string().into());
            a.controler_dossier();
        }
    });
    relier!(on_glisser, |a| {
        let f = a.f();
        if let Some(h) = poignee(&f) {
            // Windows prend la main sur la souris pendant le déplacement : Slint doit croire le bouton relâché.
            let faible = a.f.clone();
            let h = h as isize;
            Timer::single_shot(Duration::ZERO, move || {
                let p = slint::LogicalPosition::new(400.0, 20.0);
                let _ = faible.unwrap().window().dispatch_event_with_result(slint::platform::WindowEvent::PointerReleased { position: p, button: slint::platform::PointerEventButton::Left });
                unsafe {
                    ReleaseCapture();
                    let mut c: POINT = std::mem::zeroed();
                    GetCursorPos(&mut c);
                    PostMessageW(h as HWND, WM_NCLBUTTONDOWN, HTCAPTION as usize, (c.y << 16 | (c.x & 0xffff)) as isize);
                }
            });
        }
    });

    centrer(&f);
    if let Err(e) = f.show() {
        journal::ecrire(&format!("Fenêtre impossible : {e}"));
        return 1;
    }
    let (forme, taille, faible) = (Timer::default(), Rc::new(Cell::new((0, 0))), f.as_weak());
    let (signale, echelle) = (RefCell::new(Some(debut)), Cell::new(f.window().scale_factor()));
    poser_logos(&f, echelle.get());
    forme.start(TimerMode::Repeated, Duration::from_millis(50), move || {
        let f = faible.unwrap();
        if let Some(h) = poignee(&f) {
            arrondir(h, &taille);
            let e = f.window().scale_factor();
            if e != echelle.replace(e) {
                poser_logos(&f, e);
            }
            if let Some(d) = signale.borrow_mut().take() {
                journal::ecrire(&format!("Fenêtre affichée en {} ms", d.elapsed().as_millis()));
                unsafe { SetForegroundWindow(h) };
            }
        }
    });
    f.invoke_reprendre_clavier();
    if auto {
        app.action.set(Action::MettreAJour);
        f.set_action_haut("Mise à jour de".into());
        f.set_etape("Fermeture de SublyCount".into());
        f.set_ecran(Ecran::Installation);
        app.attendre_fermeture(20);
    }
    let _ = slint::run_event_loop();
    let _ = f.hide();
    app.code.get()
}
