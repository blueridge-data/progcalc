# Ubuntu 24.04's own Qt (6.4). The oldest Qt progcalc supports is 22.04's, in ubuntu22.Dockerfile.
FROM ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build clang-format emacs-nox file \
        qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-declarative-dev-tools \
        qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates \
        qml6-module-qtquick-window qml6-module-qtquick-layouts qml6-module-qtqml-workerscript \
        qt6-wayland \
    && rm -rf /var/lib/apt/lists/*
