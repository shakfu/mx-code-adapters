ROOTDIR := $(shell pwd)
PKG_NAME = mx-code-adapters
MAX_VERSIONS := 8 9
BUILD ?= build
# Other checkouts, e.g. MXCODE_DIR=../mx-code; default: the submodules.
MXCODE_DIR ?=
MAX_SDK_BASE ?=
CMAKE_ARGS := $(if $(MXCODE_DIR),-DMXCODE_DIR=$(abspath $(MXCODE_DIR))) \
	$(if $(MAX_SDK_BASE),-DMAX_SDK_BASE=$(abspath $(MAX_SDK_BASE)))
# sync, sync-check: HOST=../chuck-max [ADAPTERS="ck_code"] (default: those the host has)
HOST ?=
ADAPTERS ?=
PYTEST ?= $(shell command -v pytest >/dev/null 2>&1 && echo pytest || echo "uv run --with pytest pytest")

.PHONY: all build test link setup update-submodules clean sync sync-check

all: build

build:
	@cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release $(CMAKE_ARGS) && cmake --build $(BUILD) --config Release

test: build
	@cd $(BUILD) && ctest -C Release --output-on-failure
	@$(PYTEST) -q scripts/tests

sync-check:
	@test -n "$(HOST)" || { echo "usage: make sync-check HOST=../chuck-max"; exit 2; }
	@python3 scripts/sync.py check $(HOST) $(ADAPTERS)

sync:
	@test -n "$(HOST)" || { echo "usage: make sync HOST=../chuck-max"; exit 2; }
	@python3 scripts/sync.py copy $(HOST) $(ADAPTERS)

link:
	@for MAX_VERSION in $(MAX_VERSIONS); do \
		MAX_DIR="Max $${MAX_VERSION}" ; \
		PACKAGES="$(HOME)/Documents/$${MAX_DIR}/Packages" ; \
		PACKAGE="$${PACKAGES}/$(PKG_NAME)" ; \
		if [ -d "$${PACKAGES}" ]; then \
			echo "symlinking to $${PACKAGE}" ; \
			if ! [ -L "$${PACKAGE}" ]; then \
				ln -s "$(ROOTDIR)" "$${PACKAGE}" ; \
				echo "... symlink created" ; \
			else \
				echo "... symlink already exists" ; \
			fi \
		fi \
	done

setup: update-submodules link

# Not recursive: mx-code's own Max SDK is not needed here.
update-submodules:
	@git submodule update --init

clean:
	@rm -rf $(BUILD)
