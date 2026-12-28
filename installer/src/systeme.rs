// Accès à Windows : registre, raccourcis, disque, logiciel ouvert.
use std::{ffi::{c_void, OsStr, OsString}, io, os::windows::ffi::{OsStrExt, OsStringExt}, path::{Path, PathBuf}, ptr::{null, null_mut}};
use windows_sys::{core::{GUID, HRESULT}, Win32::{Foundation::*, Storage::FileSystem::*, System::{Com::*, Registry::*, SystemInformation::*, Threading::*}, UI::{Shell::*, WindowsAndMessaging::*}}};

pub fn large(s: impl AsRef<OsStr>) -> Vec<u16> {
    s.as_ref().encode_wide().chain([0]).collect()
}

pub fn horodatage() -> String {
    let mut t: SYSTEMTIME = unsafe { std::mem::zeroed() };
    unsafe { GetLocalTime(&mut t) };
    format!("{:04}-{:02}-{:02} {:02}:{:02}:{:02}", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond)
}

pub fn date_courte() -> String {
    horodatage()[..10].replace('-', "")
}

/// Numéro de build réel de Windows (10240 et plus à partir de Windows 10, 22000 et plus pour Windows 11).
pub fn build_windows() -> u32 {
    let mut v: OSVERSIONINFOW = unsafe { std::mem::zeroed() };
    v.dwOSVersionInfoSize = size_of::<OSVERSIONINFOW>() as u32;
    unsafe { windows_sys::Wdk::System::SystemServices::RtlGetVersion(&mut v) };
    if v.dwMajorVersion >= 10 { v.dwBuildNumber } else { 0 }
}

pub fn dossier_connu(id: &GUID) -> Option<PathBuf> {
    unsafe {
        let mut p = null_mut();
        let ok = SHGetKnownFolderPath(id, 0, null_mut(), &mut p) >= 0;
        let r = ok.then(|| {
            let n = (0..).take_while(|&i| *p.add(i) != 0).count();
            PathBuf::from(OsString::from_wide(std::slice::from_raw_parts(p, n)))
        });
        CoTaskMemFree(p as *const c_void);
        r
    }
}

pub fn espace_libre(p: &Path) -> Option<u64> {
    let mut d = p;
    while !d.is_dir() {
        d = d.parent()?;
    }
    let mut n = 0u64;
    (unsafe { GetDiskFreeSpaceExW(large(d).as_ptr(), &mut n, null_mut(), null_mut()) } != 0).then_some(n)
}

// ---------------------------------------------------------------- logiciel ouvert
pub fn logiciel_ouvert() -> bool {
    unsafe {
        let h = OpenMutexW(SYNCHRONIZATION_SYNCHRONIZE, 0, large("Local\\sublycountMain").as_ptr());
        if h.is_null() {
            return GetLastError() == ERROR_ACCESS_DENIED;
        }
        CloseHandle(h);
        true
    }
}

/// Demande au logiciel de se fermer, comme un clic sur la croix. Il enregistre ses réglages lui-même.
pub fn demander_fermeture() {
    unsafe {
        let f = FindWindowW(large("SublyCountMain").as_ptr(), null());
        if !f.is_null() {
            PostMessageW(f, WM_CLOSE, 0, 0);
        }
    }
}

/// Le relais du navigateur garde son fichier ouvert. Il s'arrête sur ce signal et le navigateur le relance ensuite.
pub fn arreter_relais() {
    unsafe {
        let h = OpenEventW(EVENT_MODIFY_STATE, 0, large("Local\\sublycountHostStop").as_ptr());
        if !h.is_null() {
            SetEvent(h);
            CloseHandle(h);
            std::thread::sleep(std::time::Duration::from_millis(250));
        }
    }
}

/// Un seul installateur à la fois.
pub fn verrou_unique() -> bool {
    unsafe {
        let h = CreateMutexW(null(), 1, large("Local\\sublycountSetup").as_ptr());
        !h.is_null() && GetLastError() != ERROR_ALREADY_EXISTS
    }
}

pub fn ouvrir(p: &Path) {
    unsafe { ShellExecuteW(null_mut(), large("open").as_ptr(), large(p).as_ptr(), null(), null(), SW_SHOWNORMAL) };
}

pub fn message(texte: &str) {
    unsafe { MessageBoxW(null_mut(), large(texte).as_ptr(), large("SublyCount").as_ptr(), MB_ICONINFORMATION | MB_OK) };
}

// ---------------------------------------------------------------- registre (utilisateur courant seulement)
#[derive(Clone, Debug, PartialEq)]
pub struct Valeur {
    pub nom: String,
    pub genre: u32,
    pub octets: Vec<u8>,
}

fn erreur(code: u32) -> io::Result<()> {
    if code == 0 { Ok(()) } else { Err(io::Error::from_raw_os_error(code as i32)) }
}

fn texte_registre(octets: &[u8]) -> String {
    let u: Vec<u16> = octets.chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).take_while(|&c| c != 0).collect();
    String::from_utf16_lossy(&u)
}

pub fn lire_cle(cle: &str) -> Option<Vec<Valeur>> {
    unsafe {
        let mut h: HKEY = null_mut();
        if RegOpenKeyExW(HKEY_CURRENT_USER, large(cle).as_ptr(), 0, KEY_READ, &mut h) != 0 {
            return None;
        }
        let mut v = vec![];
        for i in 0.. {
            let (mut nom, mut n, mut genre, mut b, mut t) = ([0u16; 512], 512u32, 0u32, vec![0u8; 8192], 8192u32);
            if RegEnumValueW(h, i, nom.as_mut_ptr(), &mut n, null_mut(), &mut genre, b.as_mut_ptr(), &mut t) != 0 {
                break;
            }
            b.truncate(t as usize);
            v.push(Valeur { nom: String::from_utf16_lossy(&nom[..n as usize]), genre, octets: b });
        }
        RegCloseKey(h);
        Some(v)
    }
}

pub fn lire_texte(cle: &str, nom: &str) -> Option<String> {
    lire_cle(cle)?.into_iter().find(|v| v.nom.eq_ignore_ascii_case(nom) && (v.genre == REG_SZ || v.genre == REG_EXPAND_SZ)).map(|v| texte_registre(&v.octets))
}

pub fn ecrire_valeur(cle: &str, v: &Valeur) -> io::Result<()> {
    unsafe {
        let mut h: HKEY = null_mut();
        erreur(RegCreateKeyExW(HKEY_CURRENT_USER, large(cle).as_ptr(), 0, null(), 0, KEY_WRITE, null(), &mut h, null_mut()))?;
        let r = RegSetValueExW(h, large(&v.nom).as_ptr(), 0, v.genre, v.octets.as_ptr(), v.octets.len() as u32);
        RegCloseKey(h);
        erreur(r)
    }
}

pub fn ecrire_texte(cle: &str, nom: &str, texte: &str) -> io::Result<()> {
    ecrire_valeur(cle, &Valeur { nom: nom.into(), genre: REG_SZ, octets: large(texte).iter().flat_map(|c| c.to_le_bytes()).collect() })
}

pub fn ecrire_nombre(cle: &str, nom: &str, n: u32) -> io::Result<()> {
    ecrire_valeur(cle, &Valeur { nom: nom.into(), genre: REG_DWORD, octets: n.to_le_bytes().to_vec() })
}

pub fn effacer_valeur(cle: &str, nom: &str) -> io::Result<()> {
    let r = unsafe { RegDeleteKeyValueW(HKEY_CURRENT_USER, large(cle).as_ptr(), large(nom).as_ptr()) };
    if r == ERROR_FILE_NOT_FOUND { Ok(()) } else { erreur(r) }
}

/// Efface une clé sans sous-clé. Une clé qui contient autre chose reste en place.
pub fn effacer_cle(cle: &str) -> io::Result<()> {
    let r = unsafe { RegDeleteKeyW(HKEY_CURRENT_USER, large(cle).as_ptr()) };
    if r == ERROR_FILE_NOT_FOUND { Ok(()) } else { erreur(r) }
}

// ---------------------------------------------------------------- raccourcis .lnk
#[repr(C)]
struct TableLien {
    query: unsafe extern "system" fn(*mut c_void, *const GUID, *mut *mut c_void) -> HRESULT,
    add: usize,
    release: unsafe extern "system" fn(*mut c_void) -> u32,
    a: [usize; 4],
    description: unsafe extern "system" fn(*mut c_void, *const u16) -> HRESULT,
    b: usize,
    dossier: unsafe extern "system" fn(*mut c_void, *const u16) -> HRESULT,
    c: [usize; 7],
    icone: unsafe extern "system" fn(*mut c_void, *const u16, i32) -> HRESULT,
    d: [usize; 2],
    chemin: unsafe extern "system" fn(*mut c_void, *const u16) -> HRESULT,
}
#[repr(C)]
struct TableFichier {
    a: [usize; 2],
    release: unsafe extern "system" fn(*mut c_void) -> u32,
    b: [usize; 3],
    enregistrer: unsafe extern "system" fn(*mut c_void, *const u16, i32) -> HRESULT,
}
const LIEN: GUID = GUID::from_u128(0x00021401_0000_0000_c000_000000000046);
const ILIEN: GUID = GUID::from_u128(0x000214f9_0000_0000_c000_000000000046);
const IFICHIER: GUID = GUID::from_u128(0x0000010b_0000_0000_c000_000000000046);

pub fn creer_raccourci(ou: &Path, cible: &Path, icone: &Path) -> io::Result<()> {
    let com = |r: HRESULT| if r < 0 { Err(io::Error::from_raw_os_error(r)) } else { Ok(()) };
    unsafe {
        let init = CoInitializeEx(null(), COINIT_APARTMENTTHREADED as u32);
        let r = (|| {
            let mut p: *mut c_void = null_mut();
            com(CoCreateInstance(&LIEN, null_mut(), CLSCTX_INPROC_SERVER, &ILIEN, &mut p))?;
            let t = &**(p as *mut *const TableLien);
            let r = (|| {
                com((t.chemin)(p, large(cible).as_ptr()))?;
                com((t.dossier)(p, large(cible.parent().unwrap()).as_ptr()))?;
                com((t.description)(p, large(crate::langue::t("app.tagline")).as_ptr()))?;
                com((t.icone)(p, large(icone).as_ptr(), 0))?;
                let mut f: *mut c_void = null_mut();
                com((t.query)(p, &IFICHIER, &mut f))?;
                let tf = &**(f as *mut *const TableFichier);
                let r = com((tf.enregistrer)(f, large(ou).as_ptr(), 1));
                (tf.release)(f);
                r
            })();
            (t.release)(p);
            r
        })();
        if init >= 0 {
            CoUninitialize();
        }
        r
    }
}

/// Prévient l'Explorateur que des icônes ont changé.
pub fn rafraichir_icones() {
    unsafe { SHChangeNotify(SHCNE_ASSOCCHANGED as i32, SHCNF_IDLIST, null(), null()) };
}

/// Supprime le dossier temporaire de l'installateur à la prochaine ouverture de session, sans droits administrateur.
pub fn nettoyer_plus_tard(dossier: &Path) {
    let cmd = format!("cmd.exe /d /q /c rd /s /q \"{}\"", dossier.display());
    let _ = ecrire_texte("Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", "sublycountNettoyage", &cmd);
}
