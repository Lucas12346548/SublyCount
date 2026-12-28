// Prépare l'exe : interface Slint, fichiers de l'application compressés en zstd 19, version, icône et manifeste Windows.
use sha2::{Digest, Sha256};
use std::{env, fs, path::{Path, PathBuf}};

fn lister(racine: &Path, dossier: &Path, out: &mut Vec<(String, PathBuf)>) {
    let mut v: Vec<_> = fs::read_dir(dossier).unwrap().map(|e| e.unwrap().path()).collect();
    v.sort();
    for p in v {
        if p.is_dir() {
            lister(racine, &p, out);
        } else {
            out.push((p.strip_prefix(racine).unwrap().to_str().expect("nom de fichier").replace('/', "\\"), p));
        }
    }
}

fn main() {
    let ici = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let sortie = PathBuf::from(env::var("OUT_DIR").unwrap());
    let fichier_version = ici.join("../VERSION");
    let version = fs::read_to_string(&fichier_version).expect("fichier VERSION").trim().to_string();
    let nombres: Vec<u64> = version.split('.').map(|n| n.parse().expect("VERSION au format 1.2.3")).collect();
    assert_eq!(nombres.len(), 3, "VERSION au format 1.2.3");

    let charge = env::var("SUBLYCOUNT_PAYLOAD").map(PathBuf::from).unwrap_or(ici.join("payload"));
    assert!(charge.join("SublyCount.exe").is_file(), "Fichiers de l'application absents de {}. Lance build_installer.ps1.", charge.display());
    let mut fichiers = vec![];
    lister(&charge, &charge, &mut fichiers);
    let (mut brut, mut table) = (Vec::new(), String::from("&["));
    for (nom, chemin) in &fichiers {
        let d = fs::read(chemin).unwrap();
        let h: [u8; 32] = Sha256::digest(&d).into();
        table += &format!("Fichier {{ nom: {nom:?}, taille: {}, sha: {h:?} }},", d.len());
        brut.extend(d);
        println!("cargo:rerun-if-changed={}", chemin.display());
    }
    table.push(']');
    fs::write(sortie.join("fichiers.rs"), table).unwrap();
    fs::write(sortie.join("fichiers.zst"), zstd::encode_all(&brut[..], 19).unwrap()).unwrap();

    // La mention « Mises à jour automatiques » suit la même règle que l'application : dépôt et clé publique présents.
    let depot = env::var("UPDATE_REPO").unwrap_or_default();
    let maj = depot.len() > 2 && env::var("UPDATE_PUBLIC_KEY").unwrap_or_default().len() == 128;
    println!("cargo:rustc-env=SUBLYCOUNT_VERSION={version}");
    println!("cargo:rustc-env=SUBLYCOUNT_DEPOT={depot}");
    println!("cargo:rustc-env=SUBLYCOUNT_MAJ={}", if maj { "1" } else { "0" });
    for v in ["SUBLYCOUNT_PAYLOAD", "UPDATE_REPO", "UPDATE_PUBLIC_KEY"] {
        println!("cargo:rerun-if-env-changed={v}");
    }
    println!("cargo:rerun-if-changed={}", fichier_version.display());
    println!("cargo:rerun-if-changed={}", charge.display());
    println!("cargo:rerun-if-changed=legacy.txt");
    println!("cargo:rerun-if-changed=conditions.txt");

    // Textes : une table triée, une colonne par langue. Le logiciel et l'extension ont leurs propres clés, inutiles ici.
    const LANGUES: [&str; 3] = ["fr", "en", "es"];
    let lire = |l: &str| {
        let p = ici.join(format!("../langues/{l}.json"));
        println!("cargo:rerun-if-changed={}", p.display());
        serde_json::from_str::<std::collections::BTreeMap<String, String>>(&fs::read_to_string(p).expect("fichier de langue")).expect("fichier de langue au format JSON")
    };
    let langues = LANGUES.map(lire);
    let mut textes = format!("pub const LANGUES: [&str; 3] = {LANGUES:?};\nstatic TEXTES: &[(&str, [&str; 3])] = &[\n");
    for k in langues[0].keys().filter(|k| k.starts_with("setup.") || *k == "app.tagline") {
        let v: Vec<_> = langues.iter().map(|l| l.get(k).unwrap_or_else(|| panic!("{k} manque dans une langue"))).collect();
        textes += &format!("({k:?}, {v:?}),\n");
    }
    fs::write(sortie.join("textes.rs"), textes + "];\n").unwrap();
    for f in ["conditions.en.txt", "conditions.es.txt"] {
        println!("cargo:rerun-if-changed={f}");
    }

    let config = slint_build::CompilerConfiguration::new().embed_resources(slint_build::EmbedResourcesKind::EmbedFiles);
    slint_build::compile_with_config("ui/installateur.slint", config).unwrap();

    if env::var("CARGO_CFG_TARGET_OS").as_deref() == Ok("windows") {
        let n = nombres[0] << 48 | nombres[1] << 32 | nombres[2] << 16;
        let mut r = winresource::WindowsResource::new();
        r.set_icon("ui/images/sublycount.ico").set_manifest_file("setup.manifest").set_language(0x040c);
        r.set_version_info(winresource::VersionInfo::FILEVERSION, n).set_version_info(winresource::VersionInfo::PRODUCTVERSION, n);
        for (k, v) in [("ProductName", "SublyCount"), ("FileDescription", "SublyCount"), ("CompanyName", "SublyCount"), ("LegalCopyright", "SublyCount"), ("OriginalFilename", "SublyCountSetup.exe"), ("InternalName", "sublycount_setup"), ("FileVersion", &version), ("ProductVersion", &version)] {
            r.set(k, v);
        }
        r.compile().unwrap();
    }
}
