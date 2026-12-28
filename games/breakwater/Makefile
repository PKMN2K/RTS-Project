# Run at repository root: make -f games/breakwater/Makefile
BW := games/breakwater
ENGINE := games/starcraft-2/game
INCLUDES := -I. -Ishared -Ishared/types -I$(BW)/game -Igames/starcraft-2 -Ibuild/breakwater
BASE := $(INCLUDES) -std=gnu11 -Wall -Wno-unused-function -fno-strict-aliasing -O2
CFILES := $(BW)/game/battle.c $(BW)/game/combat.c $(BW)/game/scenario.c $(BW)/game/triggers.c $(BW)/game/snapshot.c $(BW)/game/island.c server/sv_world.c shared/source/vector2.c shared/source/vector3.c \
          $(ENGINE)/skills/s_attack.c $(ENGINE)/skills/s_orders.c
GODOT ?= godot
WINCC ?= x86_64-w64-mingw32-gcc
BIN := $(BW)/godot/bin
.PHONY: linux windows test
linux: build/breakwater/gdextension_interface.h $(BW)/godot/.godot/extension_list.cfg
	mkdir -p $(BIN)
	$(CC) $(BASE) -fPIC -shared -fvisibility=hidden -Wl,-z,defs $(CFILES) $(BW)/game/bridge.c -lm -o $(BIN)/breakwater.so
windows: build/breakwater/gdextension_interface.h $(BW)/godot/.godot/extension_list.cfg
	mkdir -p $(BIN)
	$(WINCC) $(BASE) -shared -static-libgcc $(CFILES) $(BW)/game/bridge.c -lm -o $(BIN)/breakwater.dll
# Register before the first editor scan. Preserve any existing list maintained by the editor.
$(BW)/godot/.godot/extension_list.cfg:
	mkdir -p $(BW)/godot/.godot
	printf '%s\n' 'res://breakwater.gdextension' > $@
build/breakwater/gdextension_interface.h:
	mkdir -p build/breakwater
	cd build/breakwater && $(GODOT) --headless --dump-gdextension-interface
test:
	mkdir -p build/breakwater
	$(CC) $(BASE) $(EXTRA) $(CFILES) $(BW)/tests/skirmish.c -lm -o build/breakwater/skirmish
	build/breakwater/skirmish
	$(CC) $(BASE) $(EXTRA) $(CFILES) $(BW)/tests/combat.c -lm -o build/breakwater/combat
	build/breakwater/combat
	$(CC) $(BASE) $(EXTRA) $(CFILES) $(BW)/tests/triggers.c -lm -o build/breakwater/triggers
	build/breakwater/triggers

# Linux developer shortcuts. Import first so Godot discovers the extension and fonts.
.PHONY: play editor check
play: linux
	$(GODOT) --headless --path $(BW)/godot --import
	$(GODOT) --path $(BW)/godot

editor: linux
	$(GODOT) --headless --path $(BW)/godot --import
	$(GODOT) --path $(BW)/godot -- --world-editor

check: linux test
	$(GODOT) --headless --path $(BW)/godot --import
	$(GODOT) --headless --path $(BW)/godot --quit-after 120 -- --smoke > build/breakwater/match.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/match.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 60 --script ../tests/controls.gd > build/breakwater/controls.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/controls.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 90 --script ../tests/models.gd > build/breakwater/models.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/models.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 60 --script ../tests/world.gd > build/breakwater/world.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/world.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 60 --script ../tests/objects.gd > build/breakwater/objects.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/objects.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 165 --script ../tests/inspector.gd > build/breakwater/inspector.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/inspector.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 60 --script ../tests/armory.gd > build/breakwater/armory.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/armory.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 160 --script ../tests/weapons.gd > build/breakwater/weapons.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/weapons.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 90 --script ../tests/materials.gd > build/breakwater/materials.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/materials.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 185 --script ../tests/manager.gd > build/breakwater/manager.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/manager.log
	$(GODOT) --headless --path $(BW)/godot --quit-after 185 --script ../tests/triggers.gd > build/breakwater/triggers.log 2>&1
	grep 'BREAKWATER PASS' build/breakwater/triggers.log
	! grep -E 'SCRIPT ERROR|^ERROR:' $(addprefix build/breakwater/,match.log controls.log models.log world.log objects.log inspector.log armory.log weapons.log materials.log manager.log triggers.log)

# Keep model sources loose in exports. A mapper can edit them without a PCK rebuild.
.PHONY: export-linux export-windows
export-linux: linux
	mkdir -p build/breakwater/linux
	$(GODOT) --headless --path $(BW)/godot --import
	$(GODOT) --headless --path $(BW)/godot --export-release Linux "$(CURDIR)/build/breakwater/linux/Breakwater"
	cp -R $(BW)/models build/breakwater/linux/
	cp $(BW)/World-Editor.sh $(BW)/Object-Editor.sh $(BW)/Weapons-Editor.sh $(BW)/Model-Manager.sh $(BW)/Trigger-Editor.sh $(BW)/examples/* build/breakwater/linux/
	chmod +x build/breakwater/linux/World-Editor.sh build/breakwater/linux/Object-Editor.sh build/breakwater/linux/Weapons-Editor.sh build/breakwater/linux/Model-Manager.sh build/breakwater/linux/Trigger-Editor.sh
export-windows: windows
	mkdir -p build/breakwater/windows
	$(GODOT) --headless --path $(BW)/godot --import
	$(GODOT) --headless --path $(BW)/godot --export-release Windows "$(CURDIR)/build/breakwater/windows/Breakwater.exe"
	cp -R $(BW)/models build/breakwater/windows/
	cp $(BW)/World-Editor.cmd $(BW)/Object-Editor.cmd $(BW)/Weapons-Editor.cmd $(BW)/Model-Manager.cmd $(BW)/Trigger-Editor.cmd $(BW)/examples/* build/breakwater/windows/
