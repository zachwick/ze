INSTALL_LOC ?= $(HOME)/.local/bin
CFLAGS += -std=c11 -Wall -Wextra -pedantic -O2 -Iinclude `pkg-config --cflags guile-3.0`
DEBUG_CFLAGS = -std=c11 -Wall -Wextra -pedantic -g -O0 -Iinclude `pkg-config --cflags guile-3.0`
LIBS = `pkg-config --libs guile-3.0`

SRC = \
  src/main.c \
  src/state.c \
  src/terminal.c \
  src/status.c \
  src/syntax.c \
  src/theme.c \
  src/row.c \
  src/edit.c \
  src/fileio.c \
  src/search.c \
  src/buffer.c \
  src/render.c \
  src/input.c \
  src/plugins.c \
  src/hooks.c \
  src/util.c

OBJ = $(SRC:.c=.o)
DEBUG_OBJ = $(SRC:.c=.debug.o)
HDRS = $(wildcard include/*.h)

all: ze

build: ze

docs:
	doxygen Doxyfile

ze: $(OBJ)
	$(CC) -o $@ $(OBJ) $(LIBS)

ze-debug: $(DEBUG_OBJ)
	$(CC) -g -o $@ $(DEBUG_OBJ) $(LIBS)

%.debug.o: %.c $(HDRS)
	$(CC) $(DEBUG_CFLAGS) -c $< -o $@

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

test: ze-debug
	python3 scripts/valgrind_pty.py
	python3 scripts/repl_pty.py

# Copy shipped files into $(HOME)/.ze without overwriting existing user files.
install-config:
	mkdir -p $(HOME)/.ze
	if [ ! -f $(HOME)/.ze/zerc.scm ]; then cp zerc.scm $(HOME)/.ze/; fi
	mkdir -p $(HOME)/.ze/plugins
	if [ -d plugins ]; then \
	  (cd plugins && find . -type f | while read -r f; do \
	    dest="$(HOME)/.ze/plugins/$$f"; \
	    mkdir -p "$$(dirname "$$dest")"; \
	    if [ ! -e "$$dest" ]; then cp "$$f" "$$dest"; fi; \
	  done); \
	fi
	mkdir -p $(HOME)/.ze/templates
	if [ -d templates ]; then \
	  (cd templates && find . -type f | while read -r f; do \
	    dest="$(HOME)/.ze/templates/$$f"; \
	    mkdir -p "$$(dirname "$$dest")"; \
	    if [ ! -e "$$dest" ]; then cp "$$f" "$$dest"; fi; \
	  done); \
	fi
	@echo "Installed missing ze config and plugins under $(HOME)/.ze"
	@echo "Existing files were left unchanged. To refresh a shipped plugin you have not customized, copy it from the repo."
	@if [ -f $(HOME)/.ze/plugins/go-to-line.scm ] || [ -f $(HOME)/.ze/plugins/save-and-format.scm ] || [ -f $(HOME)/.ze/plugins/file-header.scm ] || [ -f $(HOME)/.ze/plugins/hello.scm ] || [ -f $(HOME)/.ze/plugins/format.scm ]; then \
	  echo "Note: demo plugins still in $(HOME)/.ze/plugins will load at startup. Move them to $(HOME)/.ze/plugins/examples/ or delete them if you do not want C-g, postSaveHook, or other demo bindings replaced."; \
	fi

install: build install-config
	mkdir -p $(INSTALL_LOC)
	rm -f $(INSTALL_LOC)/ze
	cp ze $(INSTALL_LOC)/ze

clean:
	rm -f ze ze-debug $(OBJ) $(DEBUG_OBJ)
