# Both executables use the same project ID for discovery, playtesting and user state.
SW_ID := star-wars
SW_DIR := games/$(SW_ID)
SW_APP := $(BIN_DIR)/$(SW_ID)$(EXE_EXT)
SW_EDITOR := $(BIN_DIR)/$(SW_ID)-editor$(EXE_EXT)
SW_PROJECT := $(SW_DIR)/project.c $(SW_DIR)/project.h
SW_SRC := $(SW_DIR)/runtime.c $(SW_DIR)/project.c
SW_DEPS := $(SHARED_LIB) $(JASS_LIB) $(SHEET_LIB) $(GAME_LIB) $(RENDERER_LIB) $(MENU_LIB) $(WC3_EOS_RUNTIME) $(EOS_BUILD_CONFIG)
SW_DEPS += $(APP_SRCS) $(WC3_COMMON_SRCS) $(CLIENT_HEADERS) $(COMMON_HEADERS) $(SW_SRC) $(SW_DIR)/project.h $(SW_DIR)/game.mk
SW_GAME := -UBZ_GAME -DBZ_GAME=\"$(SW_ID)\"
SW_FLAGS := $(WC3_FDF_CFLAGS) $(WC3_EOS_CFLAGS) -DBZ_CLIENT_WORLD $(SW_GAME) -DBZ_PROJECT_STARTUP
SW_LINK := $(SW_SRC) -lsheet -lshared -ljass -lgame -lrenderer -lmenu $(LIBS) $(WC3_FFMPEG_LIBS) $(WC3_EOS_LIBS) -lz
$(eval $(call app_schema,$(SW_APP),$(SW_DEPS),$(SW_ID),$(SW_FLAGS),$(SW_LINK),$(WC3_DIR)/common/world_w3.c,star-wars-defaults))

.PHONY: star-wars-pair star-wars-editor star-wars star-wars-defaults test-star-wars
star-wars-pair: star-wars star-wars-editor
star-wars: $(SW_APP)
star-wars-defaults: install-common-share
	@mkdir -p $(SHARE_INSTALL)/$(SW_ID)
	@cp -R $(WC3_DIR)/share/. $(SHARE_INSTALL)/$(SW_ID)/
star-wars-editor: $(SW_EDITOR)
	@mkdir -p $(BIN_DIR)/fonts
	@cp games/breakwater/godot/fonts/Barlow-*.ttf games/breakwater/godot/fonts/OFL.txt $(BIN_DIR)/fonts/

$(SW_EDITOR): $(WC3_DIR)/editor/main.c $(WC3_DIR)/editor/launch.c $(WC3_PANEL) $(SW_PROJECT) $(SW_DIR)/browser.c $(SW_DIR)/browser.h $(SW_DIR)/game.mk | $(BIN_DIR)
	$(CC) $(CFLAGS) $(SW_GAME) -DBZ_PROJECT_EDITOR -I$(SW_DIR) -I$(WC3_DIR)/editor -o $@ $(filter %.c,$^) $(LDFLAGS) $(LIBS) -lz -lm $(WC3_DIALOG_LIBS)

test-star-wars: star-wars-pair
	python3 $(SW_DIR)/tests/project.py $(BIN_DIR)
