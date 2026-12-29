# SPDX-License-Identifier: MPL-2.0
# Link the manager renderer separately on Darwin, with the original SDK objects,
# without NBT_MACOS_PREVIEW, Cocoa or any of the Mac layout overrides.
BUILD_DIR := build/orbit-native
CC := clang
CXX := clang++
CFLAGS := -O1 -D_DARWIN_C_SOURCE
CXXFLAGS := $(CFLAGS)
include Makefile
export CPLUS_INCLUDE_PATH := $(NBT_SDK_DIR)/third_party/OpenGL-Registry/api:$(NBT_SDK_DIR)/third_party/EGL-Registry/api

native_src := $(addprefix src/gui/,screen_gles screen_window_kd volume_osd volume_osd_wal volume_pill install_card_helpers screen_motion status_draw telemetry hmi_hold orbit orbit_menu orbit_motion orbit_road orbit_texture app_icons frame ui_renderer ui_view \
 install_draw install_steps install_view text text_tables screen_window theme) \
 src/platform/unit src/model/theme src/model/language src/core/system src/core/text src/storage/presentation src/storage/durable_text \
 src/storage/path_open src/storage/path_policy src/storage/path_rules src/storage/managed_root \
 src/display/tool_left src/display/wal_layer src/display/wal_gate src/display/layer_manager src/display/layer_control src/process/child_spawn src/log/log \
 src/lifecycle/manager_native_audio
native_deps = $(addprefix $(OBJ_DIR)/host/,$(addsuffix .o,$(native_src))) $(ZSTD_HOST_OBJ) $(GUI_LVGL_LIBS) $(SDK_TEXT_LIB) $(SDK_KD_LIB)
$(BUILD_DIR)/redraw: $(OBJ_DIR)/host/tests/test_redraw.o $(OBJ_DIR)/host/tests/fake_screen.o $(native_deps)
	$(CXX) $(LDFLAGS) -Wl,-dead_strip -o $@ $^ -lz
$(BUILD_DIR)/theme: $(OBJ_DIR)/testing/tests/test_theme.o $(OBJ_DIR)/testing/src/storage/managed_root.o $(filter-out $(OBJ_DIR)/host/src/storage/managed_root.o,$(native_deps))
	$(CXX) $(LDFLAGS) -Wl,-dead_strip -o $@ $^ -lz
$(BUILD_DIR)/orbit: $(OBJ_DIR)/host/tools/macos/test_orbit.o $(native_deps)
	$(CXX) $(LDFLAGS) -Wl,-dead_strip -o $@ $^ -lz

$(BUILD_DIR)/telemetry: $(OBJ_DIR)/host/tests/test_telemetry.o $(OBJ_DIR)/host/src/gui/telemetry.o $(OBJ_DIR)/host/src/gui/hmi_hold.o
	$(CXX) $(LDFLAGS) -Wl,-dead_strip -o $@ $^

$(BUILD_DIR)/touch: $(addprefix $(OBJ_DIR)/host/,tests/test_touch.o src/gui/touch_input.o src/sdk/touch_input.o src/log/log.o)
	$(CXX) $(LDFLAGS) -Wl,-dead_strip -o $@ $^

$(BUILD_DIR)/navigation: $(addprefix $(OBJ_DIR)/host/,tests/test_navigation.o src/navigation/channel.o src/navigation/guidance.o src/navigation/glyph.o src/process/terminal.o src/process/display.o src/gui/hmi_hold.o)
	$(CXX) $(LDFLAGS) -Wl,-dead_strip -o $@ $^

.PHONY: check-core
check-core: $(BUILD_DIR)/touch $(BUILD_DIR)/navigation $(BUILD_DIR)/telemetry $(BUILD_DIR)/redraw $(BUILD_DIR)/theme $(BUILD_DIR)/orbit
	$(BUILD_DIR)/touch
	$(BUILD_DIR)/navigation
	$(BUILD_DIR)/telemetry
	$(BUILD_DIR)/theme
	$(BUILD_DIR)/redraw
