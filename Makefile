# Shortcuts for building progcalc. Everything runs in the Docker toolchain containers, through
# bin/build and bin/package; make help lists the targets.

DOCKER_RUN = docker run --rm -u "$$(id -u):$$(id -g)" -v "$(CURDIR):/src" -w /src
SOURCES = $(wildcard engine/*.cpp engine/*.h app/*.cpp app/*.h tests/*.cpp)

.DEFAULT_GOAL := build
.PHONY: help build ubuntu ubuntu22 all run screenshots format \
        package package-ubuntu package-ubuntu22 packages install clean distclean

help: ## List the targets
	@grep -E '^[a-z0-9-]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  make %-17s %s\n", $$1, $$2}'

build: ## Build and test for Omarchy (Arch, current Qt): build/arch/progcalc
	bin/build arch

ubuntu: ## Build and test on Ubuntu 24.04 (Qt 6.4)
	bin/build ubuntu

ubuntu22: ## Build and test on Ubuntu 22.04 (Qt 6.2, the oldest supported)
	bin/build ubuntu22

all: build ubuntu ubuntu22 ## Build and test on all three

run: build ## Build, then open the calculator
	build/arch/progcalc

screenshots: build ## Save screenshots of the window in build/screenshots
	mkdir -p build/screenshots
	QT_QPA_PLATFORM=offscreen PROGCALC_SCREENSHOTS=$(CURDIR)/build/screenshots build/arch/app_tests Screenshots

format: ## Format the C++ with clang-format
	$(DOCKER_RUN) progcalc-ubuntu clang-format -i $(SOURCES)

package: ## Arch package for Omarchy, from committed code, in dist/
	bin/package arch

package-ubuntu: ## .deb for Ubuntu 24.04, in dist/
	bin/package ubuntu

package-ubuntu22: ## .deb for Ubuntu 22.04, in dist/
	bin/package ubuntu22

packages: package package-ubuntu package-ubuntu22 ## All three packages

install: package ## Arch package, installed on this machine (asks for your password)
	sudo pacman -U "$$(ls -t dist/progcalc-*.pkg.tar.zst | grep -v -- -debug- | head -1)"

clean: ## Remove the builds (build/)
	rm -rf build

distclean: clean ## Remove the builds and the packages (build/ and dist/)
	rm -rf dist
