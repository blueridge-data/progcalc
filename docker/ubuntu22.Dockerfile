# The oldest toolchain: Ubuntu 22.04's own Qt (6.2) and CMake (3.22), the oldest progcalc supports.
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build file \
        qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-declarative-dev-tools libqt6opengl6-dev libgl-dev \
        qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates \
        qml6-module-qtquick-window qml6-module-qtquick-layouts qml6-module-qtqml-workerscript \
        qt6-wayland \
    && rm -rf /var/lib/apt/lists/*
