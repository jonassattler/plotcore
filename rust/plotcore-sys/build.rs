// SPDX-FileCopyrightText: 2026 Jonas Sattler
// SPDX-License-Identifier: BSD-3-Clause

//! Compiles plotcore -- the core and its C interface -- into a static library
//! linked into whatever depends on this crate. No CMake and no libclang: the
//! sources are listed here and the bindings are checked in (src/lib.rs).

use std::path::PathBuf;

const SOURCES: &[&str] = &[
    "cpp/src/Budget.cpp",
    "cpp/src/Camera.cpp",
    "cpp/src/Figure.cpp",
    "cpp/src/FigureKinds.cpp",
    "cpp/src/Format.cpp",
    "cpp/src/Json.cpp",
    "cpp/src/Levels.cpp",
    "cpp/src/Numbers.cpp",
    "cpp/src/Palettes.cpp",
    "cpp/src/Parallel.cpp",
    "cpp/src/Plot.cpp",
    "cpp/src/Projection.cpp",
    "cpp/src/Pyramid.cpp",
    "cpp/src/References.cpp",
    "cpp/src/Markers.cpp",
    "cpp/src/Png.cpp",
    "cpp/src/Scatter.cpp",
    "cpp/src/Svg.cpp",
    "cpp/src/Tags.cpp",
    "cpp/src/Ticks.cpp",
    "cpp/src/TimeBase.cpp",
    "c/plotcore.cpp",
];

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").expect("cargo sets it"));
    // The sources are this crate's cpp/ and c/: links to the repository's own,
    // which cargo follows when it packages the crate, so a packaged crate
    // carries copies and needs no repository around it. A checkout made without
    // symbolic links -- Git for Windows' default -- has each link as a text
    // file naming its target, and is reached from rust/plotcore-sys instead.
    let root = if manifest.join("c/plotcore.h").is_file() {
        manifest.clone()
    } else {
        manifest.join("../..")
    };
    let version = std::env::var("CARGO_PKG_VERSION").expect("cargo sets it");

    let mut build = cc::Build::new();
    build
        .cpp(true)
        .std("c++20")
        .include(root.join("cpp/include"))
        .include(root.join("c"))
        .define("PLOTCORE_VERSION_STRING", Some(format!("\"{version}\"").as_str()))
        .warnings(false);
    if build.get_compiler().is_like_msvc() {
        build.flag("/utf-8");
    }
    // Apple's libc++ writes a double with std::to_chars (Format.cpp) from macOS
    // 13.3, and refuses to compile the call for anything older -- which is
    // rustc's default target for every Mac. A build that names a target of its
    // own keeps it; one that names none, or an older one, is built for 13.3.
    let target = std::env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();
    if target == "macos" {
        let named = std::env::var("MACOSX_DEPLOYMENT_TARGET").ok();
        let recent = named.as_deref().is_some_and(|v| {
            let mut parts = v.split('.').map(|p| p.parse::<u32>().unwrap_or(0));
            let (major, minor) = (parts.next().unwrap_or(0), parts.next().unwrap_or(0));
            (major, minor) >= (13, 3)
        });
        if !recent {
            build.flag("-mmacosx-version-min=13.3");
        }
    }
    for source in SOURCES {
        let path = root.join(source);
        println!("cargo:rerun-if-changed={}", path.display());
        build.file(path);
    }
    // Not plotcore: the C sizes of its structures, which the test holds the
    // checked-in bindings to.
    let sizes = manifest.join("csrc/sizes.cpp");
    println!("cargo:rerun-if-changed={}", sizes.display());
    println!("cargo:rerun-if-env-changed=MACOSX_DEPLOYMENT_TARGET");
    build.file(sizes);
    // cpp/src for its private headers, which no source above names.
    for header in ["cpp/include/plotcore", "cpp/src", "c"] {
        println!("cargo:rerun-if-changed={}", root.join(header).display());
    }
    build.compile("plotcore");

    // The pool's threads.
    if target == "linux" {
        println!("cargo:rustc-link-lib=pthread");
    }
}
