# SPDX-License-Identifier: MPL-2.0
# Loaded after the pinned SDK Makefile. Keep the submodule pristine and use
# its target-specific flags and object names on both Darwin and QNX SDP.
neon_src := $(LVGL_DIR)/src/draw/sw/blend/neon/lv_draw_sw_blend_neon_to_rgb888.c
neon_fixed := $(BUILD_DIR)/$(notdir $(neon_src))
neon_rule := $(lastword $(MAKEFILE_LIST))

# In C99 both XRGB fill helpers shift an int into the sign bit. Refuse to
# silently patch a different revision if the dependency changes.
$(neon_fixed): $(neon_src) $(neon_rule)
	@mkdir -p $(@D)
	@awk '{ n += sub(/0xFF << 24/, "0xFFu << 24"); print } END { if (n != 2) exit 1 }' $< > $@.tmp || \
	    { rm -f $@.tmp; echo "Review LVGL NEON fill fix for $<" >&2; exit 1; }
	@mv $@.tmp $@

$(call objs,host,$(neon_src)): $(neon_fixed) $(call stamp,host)
	@mkdir -p $(@D)
	$(CC) $(INC) $(HOST_CFLAGS) -I$(dir $(neon_src)) -MMD -MP -c $(neon_fixed) -o $@

$(call objs,qnx-sdp,$(neon_src)): $(neon_fixed) $(call stamp,qnx-sdp) | qnx-env
	@mkdir -p $(@D)
	. "$(QNX_ENV)" && $(QCC) $(QNX_SDP_CFLAGS) -I$(dir $(neon_src)) $(QNX_SDP_DEPFLAGS) -c $(neon_fixed) -o $@
