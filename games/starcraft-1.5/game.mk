# Native project pair. Use the WC3 simulation and desktop editor without copying their source.
SC15_DIR := games/starcraft-1.5
SC15_APP := $(BIN_DIR)/starcraft15$(EXE_EXT)
SC15_EDITOR := $(BIN_DIR)/starcraft15-editor$(EXE_EXT)
SC15_PROJECT := $(SC15_DIR)/project.c $(SC15_DIR)/project.h
SC15_SRC := $(SC15_DIR)/runtime.c $(SC15_DIR)/project.c
SC15_DEPS := $(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB) $(GAME_LIB) $(RENDERER_LIB) $(MENU_LIB) $(WC3_EOS_RUNTIME) $(EOS_BUILD_CONFIG)
SC15_DEPS += $(APP_SRCS) $(WC3_COMMON_SRCS) $(CLIENT_HEADERS) $(COMMON_HEADERS) $(SC15_SRC) $(SC15_DIR)/project.h $(SC15_DIR)/game.mk
SC15_FLAGS := $(WC3_FDF_CFLAGS) $(WC3_EOS_CFLAGS) -DBZ_CLIENT_WORLD -UBZ_GAME -DBZ_GAME=\"starcraft-1.5\" -DBZ_PROJECT_STARTUP
SC15_LINK := $(SC15_SRC) -lsheet -lshared -ljass -lgame -lrenderer -lmenu $(LIBS) $(WC3_FFMPEG_LIBS) $(WC3_EOS_LIBS) -lz
$(eval $(call app_schema,$(SC15_APP),$(SC15_DEPS),starcraft15,$(SC15_FLAGS),$(SC15_LINK),$(WC3_DIR)/common/world_w3.c))

.PHONY: sc15-pair sc15-editor starcraft15 sc15-defaults test-sc15
sc15-pair: starcraft15 sc15-editor
starcraft15: $(SC15_APP) sc15-defaults
sc15-defaults: install-share
	@mkdir -p $(SHARE_INSTALL)/starcraft-1.5
	@cp -R $(WC3_DIR)/share/. $(SHARE_INSTALL)/starcraft-1.5/
sc15-editor: $(SC15_EDITOR)
	@mkdir -p $(BIN_DIR)/fonts
	@cp games/breakwater/godot/fonts/Barlow-*.ttf games/breakwater/godot/fonts/OFL.txt $(BIN_DIR)/fonts/

$(SC15_EDITOR): $(WC3_DIR)/editor/main.c $(WC3_DIR)/editor/launch.c $(WC3_PANEL) $(SC15_PROJECT) $(SC15_DIR)/browser.c $(SC15_DIR)/browser.h $(SC15_DIR)/game.mk | $(BIN_DIR)
	$(CC) $(CFLAGS) -DBZ_PROJECT_EDITOR -I$(SC15_DIR) -I$(WC3_DIR)/editor -o $@ $(filter %.c,$^) $(LDFLAGS) $(LIBS) -lz -lm $(WC3_DIALOG_LIBS)

test-sc15: sc15-pair
	python3 $(SC15_DIR)/tests/project.py $(BIN_DIR)
