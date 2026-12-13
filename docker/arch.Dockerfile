# Omarchy's toolchain: Arch's current Qt.
FROM archlinux:latest
RUN pacman -Syu --noconfirm --needed base-devel cmake ninja clang emacs-nox \
        qt6-base qt6-declarative qt6-wayland git \
    && pacman -Scc --noconfirm
