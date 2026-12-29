// Installation, mise à jour, réparation et désinstallation. Chaque changement est noté puis défait en cas d'échec ou d'annulation.
use crate::{charge, journal, systeme};
use std::{collections::BTreeSet, fs, io, path::{Component, Path, PathBuf}, sync::atomic::{AtomicBool, Ordering::SeqCst}};

pub const VERSION: &str = env!("SUBLYCOUNT_VERSION");
pub const DESINSTALLEUR: &str = "sublycount-uninstall.exe";
pub const LISTE: &str = "sublycount-install.txt";
const NOUVEAU: &str = ".sublycount-nouveau";
const ANCIEN: &str = ".sublycount-ancien";
const CORBEILLE: &str = ".sublycount-corbeille";
/// Fichiers posés par les installateurs 1.30 et 1.40, qui n'écrivaient pas de liste.
const ANCIENS_FICHIERS: &str = include_str!("../legacy.txt");

#[derive(Debug)]
pub enum Echec {
    Annule,
    Erreur(String),
}
impl From<io::Error> for Echec {
    fn from(e: io::Error) -> Self {
        if e.kind() == io::ErrorKind::Interrupted {
            return Echec::Annule;
        }
        journal::ecrire(&format!("Erreur : {e}"));
        Echec::Erreur(expliquer(&e))
    }
}

fn expliquer(e: &io::Error) -> String {
    match e.raw_os_error() {
        Some(5) => "Windows refuse l'écriture dans ce dossier. Choisis un autre dossier ou ferme le programme qui l'utilise.".into(),
        Some(32 | 33) => "Un fichier de SublyCount est utilisé par un autre programme. Ferme ton navigateur, puis réessaie.".into(),
        Some(39 | 112) => "Le disque est plein. Libère de la place, puis réessaie.".into(),
        Some(3 | 21) => "Le dossier ou le disque choisi n'est pas accessible.".into(),
        _ if e.kind() == io::ErrorKind::InvalidData || e.kind() == io::ErrorKind::UnexpectedEof => "L'installateur est abîmé. Télécharge-le à nouveau.".into(),
        _ => "Windows a renvoyé une erreur. Le journal contient le détail.".into(),
    }
}

/// Endroits touchés hors du dossier d'installation. Les tests en utilisent d'autres.
#[derive(Clone)]
pub struct Lieux {
    pub bureau: PathBuf,
    pub menu: PathBuf,
    pub donnees: PathBuf,
    pub programmes: PathBuf,
    pub cle_app: String,
    pub cle_demarrage: String,
    pub cles_navigateurs: Vec<String>,
}
impl Lieux {
    pub fn reels() -> Option<Self> {
        use windows_sys::Win32::UI::Shell::*;
        let local = systeme::dossier_connu(&FOLDERID_LocalAppData)?;
        let cv = "Software\\Microsoft\\Windows\\CurrentVersion";
        Some(Lieux {
            bureau: systeme::dossier_connu(&FOLDERID_Desktop)?,
            menu: systeme::dossier_connu(&FOLDERID_Programs)?,
            donnees: local.join("sublycount"),
            programmes: local.join("Programs"),
            cle_app: format!("{cv}\\Uninstall\\sublycount"),
            cle_demarrage: format!("{cv}\\Run"),
            cles_navigateurs: ["Google\\Chrome", "Chromium", "Microsoft\\Edge", "BraveSoftware\\Brave-Browser", "Vivaldi"].iter().map(|n| format!("Software\\{n}\\NativeMessagingHosts")).collect(),
        })
    }
    pub fn dossier_defaut(&self) -> PathBuf {
        self.programmes.join("SublyCount")
    }
    fn lien_bureau(&self) -> PathBuf {
        self.bureau.join("SublyCount.lnk")
    }
    fn lien_menu(&self) -> PathBuf {
        self.menu.join("SublyCount.lnk")
    }
}

#[derive(Clone, Debug)]
pub struct Options {
    pub dossier: PathBuf,
    pub bureau: bool,
    pub menu: bool,
    pub demarrage: bool,
}

#[derive(Clone, Debug)]
pub struct Existante {
    pub dossier: PathBuf,
    pub version: String,
}

/// Lit la version installée. Une entrée dont les fichiers ont disparu ne compte pas.
pub fn existante(l: &Lieux) -> Option<Existante> {
    let dossier = PathBuf::from(systeme::lire_texte(&l.cle_app, "InstallLocation")?.trim_matches('"'));
    let version = systeme::lire_texte(&l.cle_app, "DisplayVersion")?;
    (dossier.is_absolute() && (dossier.join(LISTE).is_file() || dossier.join("SublyCount.exe").is_file())).then_some(Existante { dossier, version })
}

pub fn options_existantes(l: &Lieux, e: &Existante) -> Options {
    Options { dossier: e.dossier.clone(), bureau: l.lien_bureau().exists(), menu: l.lien_menu().exists(), demarrage: systeme::lire_texte(&l.cle_demarrage, "sublycount").is_some() }
}

/// 1.40 et 1.40.0 sont la même version.
pub fn comparer(a: &str, b: &str) -> std::cmp::Ordering {
    let n = |s: &str| { let mut v: Vec<u32> = s.split('.').map(|x| x.parse().unwrap_or(0)).collect(); v.resize(4, 0); v };
    n(a).cmp(&n(b))
}

pub fn espace_requis() -> u64 {
    let moi = std::env::current_exe().and_then(fs::metadata).map(|m| m.len()).unwrap_or(0);
    charge::taille() + moi + 1024 * 1024
}

pub fn taille_lisible(n: u64) -> String {
    let (v, u) = if n >= 1 << 30 { (n as f64 / (1u64 << 30) as f64, "Go") } else { (n as f64 / (1u64 << 20) as f64, "Mo") };
    format!("{v:.1} {u}").replace('.', ",")
}

/// Contrôle le dossier sans rien y laisser.
pub fn verifier_dossier(d: &Path, deja_a_nous: bool) -> Result<(), String> {
    let s = d.to_string_lossy();
    let lettre = matches!(d.components().next(), Some(Component::Prefix(p)) if matches!(p.kind(), std::path::Prefix::Disk(_)));
    if s.trim().is_empty() {
        return Err("Choisis un dossier.".into());
    }
    if !d.is_absolute() || !lettre || d.components().any(|c| matches!(c, Component::ParentDir)) || s[2..].contains(['<', '>', '"', '|', '?', '*', ':', '/']) {
        return Err("Ce chemin n'est pas valable. Il commence par une lettre de disque, par exemple C:\\Jeux.".into());
    }
    if d.components().filter(|c| matches!(c, Component::Normal(_))).count() == 0 {
        return Err("Choisis un dossier, pas la racine du disque.".into());
    }
    if s.encode_utf16().count() > 200 {
        return Err("Ce chemin est trop long.".into());
    }
    if let Ok(w) = std::env::var("SystemRoot") {
        if d.to_string_lossy().to_lowercase().starts_with(&w.to_lowercase()) {
            return Err("N'installe pas dans le dossier de Windows.".into());
        }
    }
    let mut parent = d;
    while !parent.exists() {
        parent = match parent.parent() { Some(p) => p, None => return Err("Ce disque n'existe pas.".into()) };
    }
    if !parent.is_dir() {
        return Err("Un fichier porte déjà ce nom.".into());
    }
    let essai = parent.join(format!(".sublycount-essai-{}", std::process::id()));
    if fs::write(&essai, b"x").and_then(|_| fs::remove_file(&essai)).is_err() {
        let _ = fs::remove_file(&essai);
        return Err("Tu n'as pas le droit d'écrire dans ce dossier. Choisis-en un autre.".into());
    }
    match systeme::espace_libre(d) {
        Some(libre) if libre >= espace_requis() * if deja_a_nous { 2 } else { 1 } => {}
        Some(_) => return Err("Il n'y a pas assez de place sur ce disque.".into()),
        None => return Err("Windows ne donne pas l'espace libre de ce disque.".into()),
    }
    if !deja_a_nous && !a_nous(d) {
        if let Some(f) = charge::FICHIERS.iter().find(|f| d.join(f.nom).exists()) {
            return Err(format!("Ce dossier contient déjà un fichier « {} ». Choisis un dossier vide.", f.nom));
        }
    }
    Ok(())
}

fn a_nous(d: &Path) -> bool {
    d.join(LISTE).is_file() || (d.join("SublyCount.exe").is_file() && d.join("sublycount-host.exe").is_file())
}

// ---------------------------------------------------------------- liste d'installation
#[derive(Default, Debug)]
struct Liste {
    fichiers: Vec<String>,
    dossiers: Vec<PathBuf>,
}

fn nom_sur(nom: &str) -> bool {
    !nom.is_empty() && !nom.contains(':') && Path::new(nom).components().all(|c| matches!(c, Component::Normal(_)))
}

fn lire_liste(d: &Path) -> Liste {
    let mut l = Liste::default();
    match fs::read_to_string(d.join(LISTE)) {
        Ok(t) => {
            for ligne in t.lines() {
                if let Some(f) = ligne.strip_prefix("fichier=").and_then(|f| f.get(65..)).filter(|f| nom_sur(f)) {
                    l.fichiers.push(f.into());
                } else if let Some(p) = ligne.strip_prefix("dossier=").map(PathBuf::from).filter(|p| p.is_absolute() && d.starts_with(p)) {
                    l.dossiers.push(p);
                }
            }
            l.fichiers.push(LISTE.into());
        }
        Err(_) if a_nous(d) => {
            l.fichiers = ANCIENS_FICHIERS.lines().map(String::from).collect();
            l.dossiers.push(d.into());
        }
        Err(_) => {}
    }
    l
}

// ---------------------------------------------------------------- transaction
enum Retour {
    FichierCree(PathBuf),
    DossierCree(PathBuf),
    Deplace { de: PathBuf, vers: PathBuf },
    Contenu(PathBuf, Option<Vec<u8>>),
    Cle(String, Option<Vec<systeme::Valeur>>),
    Valeur(String, String, Option<systeme::Valeur>),
}

struct Travail<'a> {
    faits: Vec<Retour>,
    annuler: &'a AtomicBool,
    progres: &'a dyn Fn(f32, &str),
}
impl Travail<'_> {
    fn point(&self) -> Result<(), Echec> {
        if self.annuler.load(SeqCst) { Err(Echec::Annule) } else { Ok(()) }
    }
    fn creer_dossier(&mut self, d: &Path) -> io::Result<()> {
        if d.is_dir() {
            return Ok(());
        }
        if let Some(p) = d.parent() {
            self.creer_dossier(p)?;
        }
        fs::create_dir(d)?;
        self.faits.push(Retour::DossierCree(d.into()));
        Ok(())
    }
    fn deplacer(&mut self, de: PathBuf, vers: PathBuf) -> io::Result<()> {
        self.creer_dossier(vers.parent().unwrap())?;
        patienter(|| fs::rename(&de, &vers))?;
        self.faits.push(Retour::Deplace { de, vers });
        Ok(())
    }
    fn garder_contenu(&mut self, p: &Path) -> io::Result<()> {
        let avant = match fs::read(p) { Ok(b) => Some(b), Err(e) if e.kind() == io::ErrorKind::NotFound => None, Err(e) => return Err(e) };
        self.faits.push(Retour::Contenu(p.into(), avant));
        Ok(())
    }
    fn garder_cle(&mut self, c: &str) {
        self.faits.push(Retour::Cle(c.into(), systeme::lire_cle(c)));
    }
    fn garder_valeur(&mut self, c: &str, nom: &str) {
        let v = systeme::lire_cle(c).and_then(|v| v.into_iter().find(|v| v.nom.eq_ignore_ascii_case(nom)));
        self.faits.push(Retour::Valeur(c.into(), nom.into(), v));
    }
    /// Défait tout, du dernier changement au premier.
    fn defaire(&mut self) {
        journal::ecrire(&format!("Retour en arrière : {} changements", self.faits.len()));
        while let Some(r) = self.faits.pop() {
            let ok = match &r {
                Retour::FichierCree(p) => sans_absence(patienter(|| fs::remove_file(p))),
                Retour::DossierCree(p) => { let _ = fs::remove_dir(p); Ok(()) }
                Retour::Deplace { de, vers } => patienter(|| fs::rename(vers, de)),
                Retour::Contenu(p, Some(b)) => fs::write(p, b),
                Retour::Contenu(p, None) => sans_absence(fs::remove_file(p)),
                Retour::Cle(c, avant) => systeme::effacer_cle(c).and_then(|_| avant.iter().flatten().try_for_each(|v| systeme::ecrire_valeur(c, v))),
                Retour::Valeur(c, _, Some(v)) => systeme::ecrire_valeur(c, v),
                Retour::Valeur(c, nom, None) => systeme::effacer_valeur(c, nom),
            };
            if let Err(e) = ok {
                journal::ecrire(&format!("Retour en arrière incomplet : {e}"));
            }
        }
    }
}

fn sans_absence(r: io::Result<()>) -> io::Result<()> {
    match r { Err(e) if e.kind() == io::ErrorKind::NotFound => Ok(()), r => r }
}

/// Un antivirus ou un programme qui se ferme peut tenir un fichier un court instant.
fn patienter(mut f: impl FnMut() -> io::Result<()>) -> io::Result<()> {
    for _ in 0..20 {
        match f() {
            Err(e) if matches!(e.raw_os_error(), Some(5 | 32 | 33)) => std::thread::sleep(std::time::Duration::from_millis(100)),
            r => return r,
        }
    }
    f()
}

/// Supprime un dossier de travail qui n'appartient qu'à l'installateur.
fn vider(d: &Path) -> io::Result<()> {
    sans_absence(patienter(|| sans_absence(fs::remove_dir_all(d))))
}

/// Une coupure de courant pendant l'échange des fichiers laisse les anciens de côté : ils sont remis avant de continuer.
fn reprendre(d: &Path) -> io::Result<()> {
    let ancien = d.join(ANCIEN);
    if ancien.is_dir() {
        journal::ecrire("Installation coupée trouvée, anciens fichiers remis en place");
        let mut v = vec![];
        parcourir(&ancien, &mut v)?;
        for p in v {
            let vers = d.join(p.strip_prefix(&ancien).unwrap());
            fs::create_dir_all(vers.parent().unwrap())?;
            patienter(|| fs::rename(&p, &vers))?;
        }
        vider(&ancien)?;
    }
    vider(&d.join(NOUVEAU))?;
    let _ = vider(&d.join(CORBEILLE));
    Ok(())
}

fn parcourir(d: &Path, out: &mut Vec<PathBuf>) -> io::Result<()> {
    for e in fs::read_dir(d)? {
        let p = e?.path();
        if p.is_dir() { parcourir(&p, out)? } else { out.push(p) }
    }
    Ok(())
}

/// Les anciens fichiers passent à la corbeille puis disparaissent. Un fichier encore utilisé sera effacé plus tard par le logiciel.
fn jeter_anciens(d: &Path) {
    let (ancien, corbeille) = (d.join(ANCIEN), d.join(CORBEILLE));
    if ancien.is_dir() && patienter(|| fs::rename(&ancien, &corbeille)).is_ok() {
        let mut v = vec![];
        let _ = parcourir(&corbeille, &mut v);
        for (i, p) in v.iter().enumerate() {
            // À plat, pour que le logiciel sache finir le ménage.
            if patienter(|| fs::remove_file(p)).is_err() {
                let _ = fs::rename(p, corbeille.join(format!("{i}.old")));
                journal::ecrire("Un ancien fichier est encore utilisé, il sera effacé plus tard");
            }
        }
        let mut sous: Vec<_> = v.iter().flat_map(|p| p.ancestors().skip(1).take_while(|a| a.starts_with(&corbeille))).collect();
        sous.sort_by_key(|p| std::cmp::Reverse(p.as_os_str().len()));
        for p in sous {
            let _ = fs::remove_dir(p);
        }
        let _ = fs::remove_dir(&corbeille);
    }
}

/// Sous-dossiers qui contenaient les fichiers de la liste, du plus profond au moins profond.
fn sous_dossiers(d: &Path, fichiers: &[String]) -> Vec<PathBuf> {
    let v: BTreeSet<PathBuf> = fichiers.iter().flat_map(|f| Path::new(f).ancestors().skip(1).filter(|a| !a.as_os_str().is_empty()).map(|a| d.join(a))).collect();
    let mut v: Vec<_> = v.into_iter().collect();
    v.sort_by_key(|p| std::cmp::Reverse(p.components().count()));
    v
}

// ---------------------------------------------------------------- installation
pub fn installer(l: &Lieux, o: &Options, desinstalleur: &Path, annuler: &AtomicBool, progres: &dyn Fn(f32, &str)) -> Result<(), Echec> {
    journal::ecrire(&format!("Installation de la version {VERSION} dans {}", o.dossier.display()));
    let mut t = Travail { faits: vec![], annuler, progres };
    let avant = lire_liste(&o.dossier).fichiers;
    let r = etapes_installation(l, o, desinstalleur, &mut t);
    match &r {
        Ok(()) => {
            jeter_anciens(&o.dossier);
            let _ = vider(&o.dossier.join(NOUVEAU));
            for p in sous_dossiers(&o.dossier, &avant) {
                let _ = fs::remove_dir(p); // seulement s'il est vide
            }
            systeme::rafraichir_icones();
            progres(1.0, "Terminé");
            journal::ecrire("Installation réussie");
        }
        Err(e) => {
            t.defaire();
            journal::ecrire(match e { Echec::Annule => "Installation annulée", Echec::Erreur(_) => "Installation échouée" });
        }
    }
    r
}

fn etapes_installation(l: &Lieux, o: &Options, desinstalleur: &Path, t: &mut Travail) -> Result<(), Echec> {
    let d = &o.dossier;
    (t.progres)(0.0, "Vérification du PC");
    if systeme::build_windows() < 10240 {
        return Err(Echec::Erreur("SublyCount demande Windows 10 ou Windows 11.".into()));
    }
    verifier_dossier(d, a_nous(d)).map_err(Echec::Erreur)?;
    if d.is_dir() {
        reprendre(d)?;
    }
    let avant = lire_liste(d);
    t.creer_dossier(d)?;
    let mut crees: BTreeSet<PathBuf> = avant.dossiers.iter().cloned().collect();
    crees.extend(t.faits.iter().filter_map(|r| if let Retour::DossierCree(p) = r { Some(p.clone()) } else { None }));

    // 1. Tout est préparé et contrôlé à côté. L'ancienne version reste intacte pendant ce temps.
    let nouveau = d.join(NOUVEAU);
    t.creer_dossier(&nouveau)?;
    let mut noms: Vec<(String, [u8; 32])> = charge::FICHIERS.iter().map(|f| (f.nom.to_string(), f.sha)).collect();
    for (nom, _) in &noms {
        let p = nouveau.join(nom);
        t.creer_dossier(p.parent().unwrap())?;
        t.faits.push(Retour::FichierCree(p));
    }
    let taille_exe = fs::metadata(desinstalleur)?.len();
    let (total, mut fait) = ((charge::taille() + taille_exe) as f32, 0u64);
    let (stop, dire) = (t.annuler, t.progres);
    let mut avancer = |nom: &str, n: u64| {
        fait += n;
        dire(fait as f32 / total * 0.75, &format!("Copie de {}", nom.rsplit('\\').next().unwrap()));
        if stop.load(SeqCst) { Err(io::Error::from(io::ErrorKind::Interrupted)) } else { Ok(()) }
    };
    charge::extraire(&nouveau, &mut avancer)?;
    t.faits.push(Retour::FichierCree(nouveau.join(DESINSTALLEUR)));
    let sha = charge::copier(&mut fs::File::open(desinstalleur)?, &mut fs::File::create(nouveau.join(DESINSTALLEUR))?, taille_exe, &mut |n| avancer(DESINSTALLEUR, n))?;
    noms.push((DESINSTALLEUR.into(), sha));

    let mut texte = format!("SublyCount : liste des éléments installés. La désinstallation s'en sert, ne la modifie pas.\nversion={VERSION}\n");
    for (nom, sha) in &noms {
        texte += &format!("fichier={} {nom}\n", charge::hexa(sha));
    }
    for p in &crees {
        texte += &format!("dossier={}\n", p.display());
    }
    t.faits.push(Retour::FichierCree(nouveau.join(LISTE)));
    fs::write(nouveau.join(LISTE), texte)?;

    // 2. Les anciens fichiers passent de côté, les nouveaux prennent leur place.
    t.point()?;
    (t.progres)(0.78, "Mise en place des fichiers");
    systeme::arreter_relais();
    let ancien = d.join(ANCIEN);
    t.creer_dossier(&ancien)?;
    let mut anciens: BTreeSet<String> = avant.fichiers.into_iter().collect();
    anciens.extend(noms.iter().map(|n| n.0.clone()));
    anciens.insert(LISTE.into());
    for nom in &anciens {
        if d.join(nom).is_file() {
            t.point()?;
            t.deplacer(d.join(nom), ancien.join(nom))?;
        }
    }
    for nom in noms.iter().map(|n| n.0.as_str()).chain([LISTE]) {
        t.point()?;
        t.deplacer(nouveau.join(nom), d.join(nom))?;
    }

    // 3. Relecture sur le disque.
    for (i, (nom, sha)) in noms.iter().enumerate() {
        t.point()?;
        (t.progres)(0.80 + 0.12 * i as f32 / noms.len() as f32, "Contrôle des fichiers");
        if charge::empreinte(&d.join(nom))? != *sha {
            journal::ecrire(&format!("Contrôle SHA-256 faux : {nom}"));
            return Err(Echec::Erreur("Un fichier copié ne correspond pas à l'original. Vérifie ton disque, puis réessaie.".into()));
        }
    }

    // 4. Raccourcis et registre.
    t.point()?;
    (t.progres)(0.93, "Création des raccourcis");
    let (exe, icone) = (d.join("SublyCount.exe"), d.join("sublycount.ico"));
    for (voulu, lien) in [(o.bureau, l.lien_bureau()), (o.menu, l.lien_menu())] {
        t.garder_contenu(&lien)?;
        if voulu {
            t.creer_dossier(lien.parent().unwrap())?;
            systeme::creer_raccourci(&lien, &exe, &icone)?;
        } else {
            sans_absence(fs::remove_file(&lien))?;
        }
    }
    t.point()?;
    (t.progres)(0.97, "Ajout à la liste des applications");
    t.garder_valeur(&l.cle_demarrage, "sublycount");
    if o.demarrage {
        systeme::ecrire_texte(&l.cle_demarrage, "sublycount", &format!("\"{}\"", exe.display()))?;
    } else {
        systeme::effacer_valeur(&l.cle_demarrage, "sublycount")?;
    }
    let des = d.join(DESINSTALLEUR);
    t.garder_cle(&l.cle_app);
    for (nom, v) in [
        ("DisplayName", "SublyCount".to_string()),
        ("DisplayVersion", VERSION.into()),
        ("Publisher", "SublyCount".into()),
        ("DisplayIcon", icone.display().to_string()),
        ("InstallLocation", d.display().to_string()),
        ("InstallDate", systeme::date_courte()),
        ("UninstallString", format!("\"{}\" /uninstall", des.display())),
        ("QuietUninstallString", format!("\"{}\" /uninstall /S", des.display())),
        ("ModifyPath", format!("\"{}\" /modifier", des.display())),
    ] {
        systeme::ecrire_texte(&l.cle_app, nom, &v)?;
    }
    if !env!("SUBLYCOUNT_DEPOT").is_empty() {
        systeme::ecrire_texte(&l.cle_app, "URLInfoAbout", concat!("https://github.com/", env!("SUBLYCOUNT_DEPOT")))?;
    }
    systeme::ecrire_nombre(&l.cle_app, "EstimatedSize", (total as u64).div_ceil(1024) as u32)?;
    systeme::ecrire_nombre(&l.cle_app, "NoModify", 0)?;
    systeme::ecrire_nombre(&l.cle_app, "NoRepair", 1)?;
    t.point()
}

// ---------------------------------------------------------------- désinstallation
pub fn desinstaller(l: &Lieux, d: &Path, garder: bool, annuler: &AtomicBool, progres: &dyn Fn(f32, &str)) -> Result<(), Echec> {
    journal::ecrire(&format!("Désinstallation de {}, réglages {}", d.display(), if garder { "gardés" } else { "effacés" }));
    let mut t = Travail { faits: vec![], annuler, progres };
    let liste = lire_liste(d);
    if liste.fichiers.is_empty() {
        return Err(Echec::Erreur("La liste des fichiers installés est introuvable. Relance l'installateur et choisis Réparer.".into()));
    }
    let r = etapes_desinstallation(l, d, &liste, &mut t);
    if r.is_err() {
        t.defaire();
        journal::ecrire("Désinstallation arrêtée, tout est remis en place");
        return r;
    }
    progres(0.85, "Nettoyage");
    jeter_anciens(d);
    if !garder {
        effacer_reglages(&l.donnees);
    }
    // Seuls les dossiers vides créés par l'installateur partent, du plus profond au moins profond.
    let mut vides = sous_dossiers(d, &liste.fichiers);
    let mut crees = liste.dossiers;
    crees.sort_by_key(|p| std::cmp::Reverse(p.components().count()));
    vides.extend(crees);
    for p in vides.iter().filter(|p| **p != l.programmes) {
        let _ = fs::remove_dir(p);
    }
    systeme::rafraichir_icones();
    progres(1.0, "Terminé");
    journal::ecrire("Désinstallation réussie");
    Ok(())
}

fn etapes_desinstallation(l: &Lieux, d: &Path, liste: &Liste, t: &mut Travail) -> Result<(), Echec> {
    (t.progres)(0.05, "Préparation");
    reprendre(d)?;
    systeme::arreter_relais();
    // Clés posées par le logiciel pour parler au navigateur, seulement si elles mènent à son dossier.
    let donnees = l.donnees.to_string_lossy().to_lowercase();
    for base in &l.cles_navigateurs {
        for nom in ["com.sublycount.app", "com.welloxx.duo"] {
            let c = format!("{base}\\{nom}");
            if systeme::lire_texte(&c, "").is_some_and(|v| v.to_lowercase().starts_with(&donnees)) {
                t.garder_cle(&c);
                systeme::effacer_cle(&c)?;
            }
        }
    }
    let ancien = d.join(ANCIEN);
    t.creer_dossier(&ancien)?;
    for (i, nom) in liste.fichiers.iter().enumerate() {
        t.point()?;
        (t.progres)(0.1 + 0.6 * i as f32 / liste.fichiers.len() as f32, "Retrait des fichiers");
        if d.join(nom).is_file() {
            t.deplacer(d.join(nom), ancien.join(nom))?;
        }
    }
    t.point()?;
    (t.progres)(0.75, "Retrait des raccourcis et du registre");
    for lien in [l.lien_bureau(), l.lien_menu()] {
        t.garder_contenu(&lien)?;
        sans_absence(fs::remove_file(&lien))?;
    }
    t.garder_valeur(&l.cle_demarrage, "sublycount");
    systeme::effacer_valeur(&l.cle_demarrage, "sublycount")?;
    t.garder_cle(&l.cle_app);
    systeme::effacer_cle(&l.cle_app)?;
    t.point()
}

/// Efface les fichiers connus du logiciel. Un fichier ajouté par l'utilisateur reste, avec son dossier.
fn effacer_reglages(d: &Path) {
    let mut noms: Vec<String> = ["session-comptes.json", "extension.json", "bilan-jour.json", "journal.txt", "liaison-locale.txt", "reprise-reglages.txt", "session-comptes.json.tmp", "extension.json.tmp", "bilan-jour.json.tmp", "session-comptes.json.bak", "extension.json.bak", "bilan-jour.json.bak", "session-comptes.json.bak.tmp", "extension.json.bak.tmp", "bilan-jour.json.bak.tmp", "Images\\compteur-abonnes.png", "native\\com.sublycount.app.json", "native\\com.welloxx.duo.json", "maj\\SublyCountSetup.exe"].iter().map(|s| s.to_string()).collect();
    noms.extend(charge::FICHIERS.iter().filter_map(|f| f.nom.strip_prefix("Extension-Chrome-Brave\\")).map(|n| format!("Extension\\{n}")));
    for n in &noms {
        let _ = patienter(|| sans_absence(fs::remove_file(d.join(n))));
    }
    for s in ["Images", "native", "maj", "Extension", ""] {
        let _ = fs::remove_dir(if s.is_empty() { d.into() } else { d.join(s) });
    }
}

#[cfg(test)]
#[path = "tests.rs"]
mod tests;
