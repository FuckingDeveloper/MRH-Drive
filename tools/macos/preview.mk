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

preview_gui := app_aside app_hold app_icons app_menu app_menu_view autostart_ui batch_reply batch_ui \
 files_ui files_view frame install_draw install_steps install_view language_ui menu_keys \
 phone_layer phone_pending phone_ui phone_view reply_parser restart_ui review_permissions \
 selftest_reply selftest_ui selftest_view settings_reply settings_sections setup_ui \
 shortcut_launch shortcut_record shortcut_ui status_page status_update text text_tables theme \
 tools_ui ui_commands ui_controller ui_input ui_renderer ui_requests ui_view view_builder \
 volume_pill wifi_code worker_text
preview_src := tools/macos/menus tools/macos/sections tools/macos/home tools/macos/wallpaper tools/simulator $(addprefix src/gui/,$(preview_gui)) src/core/system src/core/text src/sdk/settings \
 src/model/language src/model/theme src/storage/presentation
preview_src += src/storage/managed_root src/storage/path_open src/storage/path_policy src/storage/path_rules \
 src/storage/durable_text src/model/bundled src/model/permissions src/model/plugin_texts_name \
 src/model/files_policy src/log/log
preview_obj := $(OBJ_DIR)/window.o $(OBJ_DIR)/help.o $(OBJ_DIR)/demo.o $(OBJ_DIR)/style.o $(OBJ_DIR)/sdk-theme.o $(OBJ_DIR)/sdk-grid.o $(OBJ_DIR)/sdk-list.o $(OBJ_DIR)/sdk-decor.o \
 $(addprefix $(OBJ_DIR)/testing/,$(addsuffix .o,$(preview_src)))
.PHONY: preview
preview: $(BUILD_DIR)/mrh-preview
$(BUILD_DIR)/mrh-preview: $(preview_obj) $(GUI_LVGL_LIBS) $(SDK_TEXT_LIB)
	$(CXX) -Wl,-dead_strip -framework Cocoa -o $@ $^ -lz
-include $(preview_obj:.o=.d)
$(OBJ_DIR)/testing/tools/simulator.o $(OBJ_DIR)/testing/src/gui/language_ui.o: CPPFLAGS += -DNBT_MACOS_PREVIEW
$(OBJ_DIR)/%.o: tools/macos/%.mm $(call stamp,host)
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -fobjc-arc -MMD -MP -c $< -o $@

# Provide the unmodified stock palette alongside a live preview override.
$(OBJ_DIR)/sdk-theme.o: $(NBT_SDK_DIR)/ui/theme.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dpalette=originalPalette -MMD -MP -c $< -o $@

# Keep the pinned SDK implementations available for all stock themes.
-include $(OBJ_DIR)/testing/tools/macos/test_home.d
$(OBJ_DIR)/testing/tools/macos/home.o $(OBJ_DIR)/testing/tools/macos/menus.o $(OBJ_DIR)/testing/tools/macos/sections.o: CPPFLAGS += -I$(NBT_SDK_DIR)/ui
$(OBJ_DIR)/sdk-grid.o: $(NBT_SDK_DIR)/ui/grid.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dgrid=stock_grid -MMD -MP -c $< -o $@

.PHONY: check-home
check-home: $(BUILD_DIR)/home-test
	@set -e; for frame in 720x270 1280x480 1440x540; do \
		NBT_SIM_FRAME=$$frame $<; \
		NBT_SIM_FRAME=$$frame $< multiple; \
	done
$(BUILD_DIR)/home-test: $(OBJ_DIR)/testing/tools/macos/test_home.o $(filter-out $(OBJ_DIR)/window.o $(OBJ_DIR)/help.o,$(preview_obj)) $(GUI_LVGL_LIBS) $(SDK_TEXT_LIB)
	$(CXX) -Wl,-dead_strip -framework Cocoa -o $@ $^ -lz

$(OBJ_DIR)/sdk-list.o: $(NBT_SDK_DIR)/ui/list.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dlist=stock_list -MMD -MP -c $< -o $@
$(OBJ_DIR)/sdk-decor.o: $(NBT_SDK_DIR)/ui/decor.cpp $(call stamp,host)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(NBT_CXXFLAGS) -Dbackdrop=stock_backdrop -Dtitle_inset=stock_title_inset -MMD -MP -c $< -o $@
