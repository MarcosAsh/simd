{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  packages = [
    pkgs.pkgsCross.aarch64-multiplatform.stdenv.cc
    pkgs.qemu-user
    pkgs.gnumake
    pkgs.git
    pkgs.ccache
    pkgs.openssh
  ];
}
