#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

tmp=$(mktemp -d "${TMPDIR:-/tmp}/nv-rs-c57d.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT

extract_blocks() {
    src=$1
    out=$2
    specs=$3
    awk -v specs="$specs" -v src="$src" '
    BEGIN {
        n = split(specs, items, "\n")
        for (i = 1; i <= n; i++) {
            if (items[i] != "") {
                want[++m] = items[i]
                found[m] = 0
                is_struct[m] = (substr(items[i], 1, 7) == "struct ") ? 1 : 0
            }
        }
        capturing = 0
        cur_idx = 0
        seen_lbrace = 0
        buf = ""
    }
    {
        if (!capturing) {
            for (i = 1; i <= m; i++) {
                if (!found[i] && index($0, want[i]) == 1) {
                    capturing = 1
                    cur_idx = i
                    found[i] = 1
                    seen_lbrace = (index($0, "{") > 0) ? 1 : 0
                    buf = $0 "\n"
                    if (!seen_lbrace && $0 ~ /;[ \t]*$/) {
                        capturing = 0
                        found[i] = 0
                        buf = ""
                    } else if (seen_lbrace && ((is_struct[i] && $0 ~ /\};[ \t]*$/) || (!is_struct[i] && $0 ~ /\}[ \t]*$/))) {
                        printf "%s\n", buf
                        capturing = 0
                        buf = ""
                    }
                    next
                }
            }
        } else {
            buf = buf $0 "\n"
            if (index($0, "{") > 0)
                seen_lbrace = 1
            if (!seen_lbrace && $0 ~ /;[ \t]*$/) {
                capturing = 0
                found[cur_idx] = 0
                buf = ""
            } else if (seen_lbrace && ((is_struct[cur_idx] && $0 ~ /^};$/) || (!is_struct[cur_idx] && $0 ~ /^}$/))) {
                printf "%s\n", buf
                capturing = 0
                buf = ""
            }
        }
    }
    END {
        if (capturing) {
            printf("unterminated block in %s: %s\n", src, want[cur_idx]) > "/dev/stderr"
            exit 1
        }
        missing = 0
        for (i = 1; i <= m; i++) {
            if (!found[i]) {
                printf("missing block in %s: %s\n", src, want[i]) > "/dev/stderr"
                missing = 1
            }
        }
        if (missing)
            exit 1
    }
    ' "$src" > "$out"
}

# Extract exact constant #defines from nvidia_rs_modeset.c so the test validates
# against the production method offsets, RM control IDs, and bitmasks.
awk '
/^#define NV_RM_OP_ALLOC / { on = 1 }
on && (/^#define / || cont) {
    print
    cont = ($0 ~ /\\$/) ? 1 : 0
}
/^#define NVDISP_CORE_WIN_ROTATED_FMT_BOUNDS_OFF / { on = 0; cont = 0 }
/^#define NV_KMS_AUDIO_CLEANUP_/ { print }
/^#define KMS_DP_RX_CAPS_/ { print }
/^#define NV_RS_KMS_LATCH_RING / { print }
/^#define NV_RS_KMS_MAX_RETAINED_DSC / { print }
' kernel-open/nvidia-modeset/nvidia_rs_modeset.c > "$tmp/modeset_defs.inc"

extract_blocks kernel-open/nvidia-modeset/nvidia_rs_modeset.c "$tmp/modeset_structs.inc" \
'struct nv_rs_dp_link_prep {
struct nvdisp_dma_ch_alloc_params {
struct nvdisp_pio_ch_alloc_params {
struct nv_rm_op_alloc_cmd {
struct nv_rm_op_control_cmd {
struct nv_rm_op_dup_cmd {
struct nv0073_get_num_heads_params {
struct nv0073_get_supported_params {
struct nv0073_get_connect_state_params {
struct nv_rs_dp_dsc_mode {
struct nv_rs_dp_dsc_plan {
struct nv_rs_rm_kernel_cb_ex {
struct nv_rs_kms_mem_entry {
struct nv_rs_vblank_waiter {
struct ca_boot_state {
struct nv_rs_kms_win_submit {
struct nv_rs_kms_cur_submit {
struct nv_rs_kms_head_state {
struct nv_rs_kms_retained_session {
struct nv_rs_kms_device {
struct nv_rs_kms_retained_dsc_cleanup {'

extract_blocks kernel-open/nvidia-modeset/nvidia_rs_modeset.c "$tmp/modeset_funcs.inc" \
'static inline bool nvdisp_core_is_c9_plus(
static bool nvdisp_pb_make_room(
static inline void nvdisp_pb_push1(
static inline void nvdisp_pb_kickoff(
static bool nvdisp_pb_wait_idle(
static bool nvdisp_poll_armed_eq(
static u32 kms_rm_alloc_root(
static u32 kms_rm_alloc_sized(
static u32 kms_rm_alloc(
static u32 kms_rm_control(
static u32 kms_rm_free_status(
static void kms_dma_release(
static int kms_find_device_instance_strict(
static u32 kms_find_device_instance(
static u32 kms_get_boot_displays(
static bool ca_dp_route_matches(
static void ca_capture_boot_route(
static u32 ca_possible_heads(
static bool ca_can_switch_sst(
static void kms_quiesce_boot_firmware_scanout(
static void kms_init_rm_display_session(
static void kms_cancel_vblank_waiters(
static void kms_dp_retain_masks_locked(
static void kms_dp_retain_pending_cleanups(
static void kms_prime_pin_put(
static void kms_release_retained_scanout_lists(
static void kms_close_device_locked(
static u32 kms_sor_protocol_for_conn(
static u32 kms_assign_sor_gsp(
static void kms_enable_hdmi_gsp(
static u32 kms_set_hdmi_audio_mute_gsp(
static u32 kms_set_dp_audio_mute_gsp(
static u32 kms_set_dfp_audio_enable_gsp(
static u32 kms_set_eld_audio_caps_gsp(
static void kms_audio_disable_head(
static void kms_audio_enable_head(
static u32 kms_query_or_protocol_gsp(
static bool kms_train_hdmi_frl_gsp(
static bool kms_set_sor_flush_mode_gsp(
static bool kms_dp2x_uhbr_has_rate(
static bool kms_train_dp2x_uhbr_gsp(
static bool kms_query_dp_caps_gsp(
static bool kms_dp_aux_transfer_gsp(
static bool kms_dp_configure_fec_gsp(
static bool kms_dp_set_sink_dsc_enable_gsp(
static bool kms_dp_clear_sink_fec_ready_gsp(
static int kms_dp_read_rx_link_caps_gsp(
static bool kms_enable_dp_manual_mode_gsp(
static bool kms_dp_config_stream_sst_gsp(
static u32 kms_dp14_norm_link_bw(
static u32 kms_dp14_norm_lanes(
static u64 kms_dp14_uncomp_cap_mbps(
static u64 kms_dp14_uncomp_cap_bps_margin(
static void kms_dp_mark_dsc_cleanup(
static u32 kms_dp_pending_dsc_mask_locked(
static u32 kms_dp_pending_dsc_mask(
static bool kms_dp_is_disconnected(
static void kms_dp_clear_disconnected(
static bool kms_dp_has_pending_power_off(
static void kms_dp_set_pending_power_off(
static void kms_dp_clear_pending_power_off(
static bool kms_dp_teardown_dsc_gsp(
static bool kms_dp_select_sst_rate(
static int kms_dp_read_rx_uhbr_mask_gsp(
static void kms_dp_wake_sink_gsp(
static bool kms_dp_prepare_link_gsp(
static bool kms_train_dp_link_prepared_gsp(
static int kms_set_monitor_power_gsp(
static u32 nvdisp_cursor_size_code(
static bool nvdisp_fourcc_is_10bpc(
static u32 nvdisp_fourcc_to_hw_fmt(
static u32 nvdisp_cursor_ctrl_disabled(
static void kms_hw_push_cursor_core(
static void kms_hw_push_dsc_core(
static bool kms_head_needs_quiesce(
static void kms_hw_push_window_iso0(
static void kms_hw_kick_window_update(
static bool kms_hw_blank_window_sync(
static void ca_independent_core_update(
static bool kms_hw_detach_head_core(
static bool kms_dp_drain_head_pending_mask(
static void kms_dp_record_rollback_cleanup(
static bool kms_hw_quiesce_one_head(
static bool kms_hw_quiesce_heads_for_enable(
static bool kms_sor_has_other_claimant(
static bool kms_hw_quiesce_sor_heads(
static bool ca_use_rgb8(
static int ca_secondary_tile(
static int ca_check_route(
static void ca_restore_boot_window_only(
static void ca_restore_boot(
static int kms_validate_mode_locked(
static void kms_hw_cursor_imm_move(
static int nvdisp_win_resolve_src_rect(
static int kms_hw_commit_head(
static u64 kms_head_hw_vblank_seq(
static int kms_get_crc32('

extract_blocks kernel-open/nvidia-drm/nvidia_rs_drm.c "$tmp/drm_structs.inc" \
'struct nv_rs_drm_fb_retire_slot {
struct nv_rs_drm_fb {
struct nv_rs_drm_crtc {'

extract_blocks kernel-open/nvidia-drm/nvidia_rs_drm.c "$tmp/drm_funcs.inc" \
'static void nv_rs_crtc_atomic_flush('

cc=${CC:-cc}
"$cc" -std=gnu11 -Wall -Wextra -Werror -I"$tmp" \
    tests/offline/nvdisp_c57d_test.c -o "$tmp/nvdisp_c57d_test"
"$tmp/nvdisp_c57d_test"
