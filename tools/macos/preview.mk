# SPDX-License-Identifier: MPL-2.0
# A separate host build, with no daemon, installer or vehicle I/O.
BUILD_DIR := build/preview
CC := clang
CXX := clang++
export CFLAGS := -O1 -D_DARWIN_C_SOURCE
export CXXFLAGS := $(CFLAGS) -Wno-error
override NBT_CXXFLAGS := -std=c++11 -fno-exceptions -fno-rtti -Wall -Wextra
include Makefile
export CPLUS_INCLUDE_PATH := $(NBT_SDK_DIR)/third_party/OpenGL-Registry/api:$(NBT_SDK_DIR)/third_party/EGL-Registry/api

preview_gui := phone_wake app_hint hidden_apps install_card_helpers screen_motion settings_view status_draw ui_defer ui_toast telemetry hmi_hold orbit orbit_menu orbit_motion orbit_road orbit_texture app_aside app_hold app_icons app_menu dock app_menu_view autostart_ui batch_reply batch_ui \
 files_ui files_view frame install_draw install_steps install_view language_ui menu_keys \
 phone_layer phone_pending phone_ui phone_view app_reply reply_parser restart_ui review_permissions \
 selftest_reply selftest_ui selftest_view settings_reply settings_sections night_settings setup_ui \
 shortcut_launch shortcut_record shortcut_ui status_page status_update text text_tables theme \
 tools_ui ui_commands ui_controller ui_input ui_renderer ui_requests ui_view view_builder \
 volume_pill wifi_code worker_text
preview_src := $(addprefix tools/macos/,themes swatches menus sections home wallpaper navigation_demo) tools/simulator \
 $(addprefix src/gui/,$(preview_gui)) src/core/system src/core/text src/sdk/settings \
 src/model/language src/model/theme src/storage/presentation
preview_src += src/navigation/guidance src/navigation/glyph
preview_src += src/platform/unit src/storage/managed_root src/storage/path_open src/storage/path_policy src/storage/path_rules \
 src/storage/durable_text src/model/bundled src/model/permissions src/model/plugin_texts_name \
 src/model/files_policy src/log/log
preview_obj := $(ZSTD_HOST_OBJ) $(addprefix $(OBJ_DIR)/,dashboard.o artwork.o controls.o panoramas.o instruments.o cards.o window.o help.o cluster.o dials.o snapshot.o demo.o style.o \
 sdk-theme.o sdk-grid.o sdk-list.o sdk-decor.o) \
 $(addprefix $(OBJ_DIR)/testing/,$(addsuffix .o,$(preview_src)))
MRH_ECOSYSTEM_DIR ?= ../MRH-Ecosystem
eco_dir := $(BUILD_DIR)/ecosystem
eco_obj := $(OBJ_DIR)/guest-off.o
ifneq ($(wildcard $(MRH_ECOSYSTEM_DIR)/include/mrh/screen.hpp),)
eco_obj := $(OBJ_DIR)/guest-on.o
eco_libs := $(addprefix $(eco_dir)/libmrh_,panel.a session.a storage.a prototypes.a core.a)
$(eco_obj): CPPFLAGS += -DMRH_WITH_ECOSYSTEM -I$(MRH_ECOSYSTEM_DIR)/include
$(eco_obj): | guest-build
.PHONY: guest-build
guest-build:
	@cmake -S "$(MRH_ECOSYSTEM_DIR)" -B "$(eco_dir)" -DCMAKE_BUILD_TYPE=Release \
		-DBUILD_TESTING=OFF -DMRH_NBT_SDK="$(abspath $(NBT_SDK_DIR))" > /dev/null
	@cmake --build "$(eco_dir)" --target mrh-service mrh_panel --parallel 4 > /dev/null
endif
$(eco_obj): tools/macos/embedded.mm $(call stamp,host)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -fobjc-arc -MMD -MP -c $< -o $@
-include $(eco_obj:.o=.d)
.PHONY: preview relink-guest
preview: $(BUILD_DIR)/mrh-preview
$(BUILD_DIR)/mrh-preview: $(preview_obj) $(GUI_LVGL_LIBS) $(SDK_TEXT_LIB) $(eco_obj) relink-guest
	$(CXX) -Wl,-dead_strip -framework Cocoa -o $@ $(filter-out relink-guest,$^) $(eco_libs) -lz
-include $(preview_obj:.o=.d)
# All objects sharing nbt_settings must agree on the preview-only choice capacity.
CPPFLAGS += -DNBT_MACOS_PREVIEW -Itools/macos
$(OBJ_DIR)/dashboard.o $(OBJ_DIR)/instruments.o $(OBJ_DIR)/cards.o: CPPFLAGS += -I$(NBT_SDK_DIR)/ui
$(OBJ_DIR)/%.o: tools/macos/%.mm $(call stamp,host)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -fobjc-arc -MMD -MP -c $< -o $@

# Provide the unmodified stock palette alongside a live preview override.
$(OBJ_DIR)/sdk-theme.o: $(NBT_SDK_DIR)/ui/theme.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dpalette=originalPalette -MMD -MP -c $< -o $@

# Keep the pinned SDK implementations available for all stock themes.
-include $(OBJ_DIR)/testing/tools/macos/test_home.d
$(addprefix $(OBJ_DIR)/testing/tools/macos/,home.o menus.o sections.o swatches.o): CPPFLAGS += -I$(NBT_SDK_DIR)/ui
$(OBJ_DIR)/sdk-grid.o: $(NBT_SDK_DIR)/ui/grid.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dgrid=stock_grid -MMD -MP -c $< -o $@

.PHONY: check-home
check-home: $(BUILD_DIR)/home-test $(BUILD_DIR)/f82-test
	$(BUILD_DIR)/f82-test
	@set -e; state=$$(mktemp -d); trap 'rm -rf "$$state"' EXIT; \
	mkdir -p "$$state/manager" "$$state/state/manager"; \
	for step in save menu override restore shortcuts layout-save layout-restore; do "$<" "$$step" "$$state"; done; \
	printf 'orbit\ninvalid\n' > "$$state/manager/theme"; \
	printf 'ru' > "$$state/manager/language"; \
	printf 'unknown\n' > "$$state/manager/motion"; \
	"$<" invalid "$$state"; echo 'Preview display settings across restarts: OK'
	@set -e; for frame in 720x270 1280x480 1440x540; do \
		NBT_SIM_FRAME=$$frame $<; \
		NBT_SIM_FRAME=$$frame $< multiple; \
	done
test_preview_libs = $(filter-out $(OBJ_DIR)/window.o $(OBJ_DIR)/help.o,$(preview_obj)) $(GUI_LVGL_LIBS) $(SDK_TEXT_LIB)
.PHONY: check-ecosystem
check-ecosystem: $(BUILD_DIR)/ecosystem-test
	@test -n "$(eco_libs)" || { echo "MRH-Ecosystem checkout required"; exit 1; }
	@set -e; umask 077; dir=$$(mktemp -d); trap 'rm -rf "$$dir"' EXIT; \
	for frame in 720x270 1280x480 1440x540; do \
	  mkdir -p "$$dir/$$frame/tools"; ln -s "$$PWD/tools/macos" "$$dir/$$frame/tools/macos"; \
	  (cd "$$dir/$$frame"; mkdir -p build/preview/user-state/manager build/preview/user-state/state/manager; \
	   NBT_SIM_FRAME=$$frame "$<"); done
$(BUILD_DIR)/ecosystem-test: tests/test_ecosystem.mm $(test_preview_libs) $(eco_obj) relink-guest
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -fobjc-arc -Wl,-dead_strip -framework Cocoa -o $@ $(filter-out relink-guest,$^) $(eco_libs) -lz
$(BUILD_DIR)/f82-test: tests/test_f82.mm $(test_preview_libs)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -fobjc-arc -Wl,-dead_strip -framework Cocoa -o $@ $^ -lz
$(BUILD_DIR)/home-test: $(OBJ_DIR)/testing/tools/macos/test_home.o $(test_preview_libs)
	$(CXX) -Wl,-dead_strip -framework Cocoa -o $@ $^ -lz

$(OBJ_DIR)/sdk-list.o: $(NBT_SDK_DIR)/ui/list.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dlist=stock_list -MMD -MP -c $< -o $@
$(OBJ_DIR)/sdk-decor.o: $(NBT_SDK_DIR)/ui/decor.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dbackdrop=stock_backdrop -Dtitle_inset=stock_title_inset -MMD -MP -c $< -o $@

.PHONY: orbit-comparison
orbit-comparison: $(BUILD_DIR)/orbit
$(BUILD_DIR)/orbit: $(OBJ_DIR)/testing/tools/macos/test_orbit.o $(filter-out $(OBJ_DIR)/window.o $(OBJ_DIR)/help.o,$(preview_obj)) $(GUI_LVGL_LIBS) $(SDK_TEXT_LIB)
	$(CXX) -Wl,-dead_strip -framework Cocoa -o $@ $^ -lz
