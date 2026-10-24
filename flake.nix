{
  description = "Experimental Qt/KDE genealogy program";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    systems.url = "github:nix-systems/x86_64-linux";
    utils = {
      url = "github:numtide/flake-utils";
      inputs.systems.follows = "systems";
    };
    treefmt-nix = {
      url = "github:numtide/treefmt-nix";
      inputs.nixpkgs.follows = "nixpkgs";
    };
    openmp-llvm23-patch = {
      url = "https://github.com/NixOS/nixpkgs/pull/575569.diff";
      flake = false;
    };
  };

  outputs =
    {
      self,
      nixpkgs,
      utils,
      treefmt-nix,
      openmp-llvm23-patch,
      ...
    }:
    utils.lib.eachDefaultSystem (
      system:
      let
        nixpkgs-patched = nixpkgs.legacyPackages.${system}.applyPatches {
          name = "nixpkgs-patched";
          src = nixpkgs;
          # TODO: remove once NixOS/nixpkgs#575569 reaches nixos-unstable
          patches = [ openmp-llvm23-patch ];
        };
        pkgs = import nixpkgs-patched {
          inherit system;
          config = {
            allowUnfree = true;
          };
        };
        build-inputs = with pkgs; [
          kdePackages.kcoreaddons
          kdePackages.kconfigwidgets
          kdePackages.ki18n
          kdePackages.kcrash
          kdePackages.kdbusaddons
          kdePackages.kxmlgui
          kdePackages.appstream-qt
          kdePackages.kirigami
          kdePackages.kiconthemes
          kdePackages.breeze-icons
          kdePackages.breeze
          kdePackages.kitemmodels
          kdePackages.kio
          kdePackages.qtbase
          kdePackages.qtwayland
          kdePackages.qtdeclarative
          kdePackages.qtwebengine
          kdePackages.qcoro
          kdePackages.plasma-integration
          kdePackages.qtmultimedia
          kdePackages.qtkeychain
          kdePackages.qtsvg
          qtnodes
          kddockwidgets-kde
          sqlite
          pipewire
          libxml2
          llvmPackages_23.openmp
        ];
        native-build-inputs = with pkgs; [
          kdePackages.wrapQtAppsHook
          kdePackages.extra-cmake-modules
          cmake
          llvmPackages_23.lld
        ];
        dev-tools = with pkgs; [
          llvmPackages_23.clang-tools
          clazy
          valgrind
          gdb
          llvmPackages_23.lldb
          qtcreator
          gersemi
          nodejs_24
          claude-code
          bashInteractive
        ];
        # TODO: fix pipewire in build variant
        opa = pkgs.llvmPackages_23.stdenv.mkDerivation {
          pname = "opa";
          version = "0.1";
          src = ./.;

          buildInputs = build-inputs;
          nativeBuildInputs = native-build-inputs;
        };
        qtnodes = pkgs.llvmPackages_23.stdenv.mkDerivation rec {
          pname = "qtnodes";
          version = "3.0.16";

          src = pkgs.fetchFromGitHub {
            owner = "paceholder";
            repo = "nodeeditor";
            rev = version;
            hash = "sha256-Y9W6CtNB36l2vzWDvlC0BnHJSNe/dN0wW7Pct+/d+1Q=";
          };

          cmakeFlags = [ "-DUSE_QT6=ON" ];

          dontWrapQtApps = true;

          nativeBuildInputs = with pkgs; [ cmake ];
          buildInputs = with pkgs; [ kdePackages.qtbase ];
        };
        kddockwidgets-kde =
          pkgs.kdePackages.callPackage "${pkgs.path}/pkgs/by-name/kd/kddockwidgets/package.nix"
            { };
        treefmtEval = treefmt-nix.lib.evalModule pkgs ./treefmt.nix;
        run-tidy = pkgs.writeShellApplication {
          name = "run-tidy";
          runtimeInputs = [
            pkgs.llvmPackages_23.clang-tools
            pkgs.cmake
          ];
          # TODO: enable on test code later
          text = ''
            cmake -S . -B build-tidy -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
            cmake --build build-tidy --target opa_autogen opa-lib_autogen
            run-clang-tidy -p build-tidy -quiet "$@" "$PWD/src/.*"
          '';
        };
        # Wrap clazy-standalone
        clazy-standalone = pkgs.clangStdenv.mkDerivation {
          name = "clazy-standalone-wrapped";
          dontUnpack = true;
          dontWrapQtApps = true;
          buildInputs = build-inputs;
          nativeBuildInputs = [ pkgs.makeWrapper ];
          installPhase = ''
            cc=${pkgs.clangStdenv.cc}
            flags="$NIX_CFLAGS_COMPILE $(cat "$cc/nix-support/libcxx-cxxflags") $(cat "$cc/nix-support/libc-cflags")"
            extra=""
            for flag in $flags; do
              extra="$extra -extra-arg=$flag"
            done
            makeWrapper ${pkgs.clazy}/bin/clazy-standalone $out/bin/clazy-standalone \
              --add-flags "$extra"
          '';
        };
        run-clazy = pkgs.writeShellApplication {
          name = "run-clazy";
          runtimeInputs = [
            pkgs.clang-tools
            clazy-standalone
            pkgs.cmake
          ];
          # TODO: enable on test code later
          text = ''
            cmake -S . -B build-tidy -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
            cmake --build build-tidy --target opa_autogen opa-lib_autogen
            run-clang-tidy -clang-tidy-binary=clazy-standalone -p build-tidy -checks=level1,no-non-pod-global-static "$@" "$PWD/src/.*"
          '';
        };
      in
      {
        packages = {
          default = opa;
          qtnodes = qtnodes;
        };
        checks = {
          ctests = opa.overrideAttrs (
            finalAttrs: previousAttrs: {
              name = "opa-ctests";
              doCheck = true;
              cmakeBuildType = "Debug";
              QT_QPA_PLATFORM = "offscreen";
              installPhase = "mkdir -p $out";
            }
          );
          clang-tidy = opa.overrideAttrs (
            finalAttrs: previousAttrs: {
              name = "opa-clang-tidy";
              nativeBuildInputs = previousAttrs.nativeBuildInputs ++ [ pkgs.clang-tools ];
              cmakeFlags = [
                # Run using the normal CMake build so we have generated headers etc. in the correct
                # places automatically.
                "-DCMAKE_CXX_CLANG_TIDY=clang-tidy"
              ];
              dontInstall = true;
            }
          );
          clang-clazy = opa.overrideAttrs (
            finalAttrs: previousAttrs: {
              name = "opa-clang-clazy";
              nativeBuildInputs = previousAttrs.nativeBuildInputs ++ [ pkgs.clazy ];
              cmakeFlags = [
                # Run using the normal CMake build so we have generated headers etc. in the correct
                # places automatically.
                "-DCMAKE_CXX_COMPILER=clazy"
              ];
              CLAZY_CHECKS = "level1,no-non-pod-global-static";
              installPhase = "mkdir -p $out";
            }
          );
          formatting = treefmtEval.config.build.check self;
        };
        devShells.default = pkgs.mkShell.override { stdenv = pkgs.llvmPackages_23.stdenv; } {
          inputsFrom = [ opa ];
          packages = dev-tools ++ [
            treefmtEval.config.build.wrapper
            run-tidy
            run-clazy
          ];
          # According to Claude, we need to manually do what wrapQtAppsHook does for the shell.
          shellHook = ''
            export QML_DIR=${pkgs.kdePackages.qtdeclarative}
            export QT_PLUGIN_PATH="${pkgs.lib.makeSearchPath pkgs.kdePackages.qtbase.qtPluginPrefix build-inputs}''${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
            export LD_LIBRARY_PATH="${
              pkgs.lib.makeLibraryPath [ pkgs.pipewire ]
            }''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
          '';
        };
        formatter = treefmtEval.config.build.wrapper;
      }
    );
}
